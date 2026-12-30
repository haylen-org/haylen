# 📖 `haylen.window`

The module `haylen.window` controls the window that the app runs in, or the canvas on the web. It covers the size, the pixel density, fullscreen, the title, the mouse cursor, the on-screen keyboard, the orientation and the status bar of phones, the system gestures at the edges of the screen, the back button, keeping the screen on, the frame rate, when the app redraws, the range of light it shows and the fold of foldable devices. On desktops it also covers frameless, transparent, always-on-top and click-through windows and their frame. The module [`haylen.display`](display.md) lists the displays. The `window` section of `haylen.json` sets the window when the app starts, as the [Lua guide](../core/lua.md) lists. Drawing works in design units, so layout code usually reads [`haylen.viewport`](viewport.md) instead of the window size. The [desktop guide](../platform/desktop.md) explains how the desktop options fit together.

```lua
local window = require('haylen.window')
```

A function that takes a boolean needs a real `true` or `false`. Any other value raises a bad argument error, such as `bad argument #1 to 'setFullscreen' (boolean expected, got number)`.

## Functions

### Size and title

#### window.attached()

Returns `true` while the app has a window, and `false` while the engine runs without one because a plugin holds it, such as for a car display or a media service that a car connects to. Without a window the app runs `source/main.lua`, its frames, its sound and the [outputs](display.md) of other displays, and lays its GUIs out at the size of its design. The events `windowAttached` and `windowDetached` tell each change, and the [lifecycle guide](../core/lifecycle.md#the-engine-without-a-window) explains when it happens.

```lua
local events = require('haylen.events')
local window = require('haylen.window')

events.on('windowAttached', function()
    print('The window came back, attached: ' .. tostring(window.attached()) .. '.')
end)
```

#### window.framebufferSize()

Returns the width and the height of the framebuffer in pixels, as two numbers. On screens of high density these are physical pixels, not window points, and fewer under the [pixel density cap](#windowsetmaxpixeldensitycap) of the app. A window without area, such as a canvas that its page hides with `display: none`, returns `0, 0`, and the app runs on without drawing a frame or laying out its UI until the window has an area again.

```lua
local window = require('haylen.window')

local width, height = window.framebufferSize()
print(string.format('Rendering at %dx%d pixels.', width, height))
```

#### window.pixelDensity()

Returns how many framebuffer pixels fit in one window point. It is `2.0` on a Retina display and `1.0` on a standard one. On Android a point is a density-independent pixel, so a phone of 420 dots per inch reports `2.625`. On the web a point is a CSS pixel. A window without area, such as a canvas that its page hides with `display: none`, keeps the value it had until it has an area again.

```lua
local window = require('haylen.window')

if window.pixelDensity() >= 2 then
    print('A screen of high density.')
end
```

#### window.maxPixelDensity()

Returns the most framebuffer pixels that the app draws in each window point, or `nil` when it draws every pixel of the display. It starts as `window.maxPixelDensity` of `haylen.json` says, which an app leaves out for every pixel.

```lua
local window = require('haylen.window')

print('Pixel density cap:', window.maxPixelDensity() or 'every pixel')
```

#### window.setMaxPixelDensity(cap)

Draws at most `cap` framebuffer pixels in each window point, or every pixel of the display with `nil`. On a display denser than the cap, such as a phone of 3 pixels in each point or a 4K monitor, the framebuffer shrinks to the cap and is stretched over the window, so the GPU fills fewer pixels at the price of sharpness. A cap of `2` keeps text and art sharp on almost every screen and fills less than half the pixels of a phone of 3 pixels in each point, and a cap below `1` draws fewer pixels than points for the slowest devices. The [rendering guide](../graphics/rendering.md#pixel-density) explains where the stretch happens on each platform.

The window keeps its size, and every size in window points and design units stays the same: [`window.framebufferSize()`](#windowframebuffersize) and [`window.pixelDensity()`](#windowpixeldensity) report the smaller framebuffer, while input, the safe area and the UI keep their place. A display that is not denser than the cap draws every pixel, and outputs on other displays always draw every pixel of their display. The cap applies from the next frame and ends with the app, and a restarted app starts with the value of `haylen.json` again. A cap that is not above `0` raises `The pixel density cap <cap> is out of range. It is a positive number of framebuffer pixels in each point. Leave it out for every pixel of the display.`.

```lua
local window = require('haylen.window')

-- A busy battle draws fewer pixels, and the calm menu gets the full sharpness of the display back.
local function startBattle()
    window.setMaxPixelDensity(1.5)
end

local function openMenu()
    window.setMaxPixelDensity(nil)
end

startBattle()
openMenu()
```

#### window.fullscreen()

Returns `true` when the window is fullscreen. The window of an Android app always fills the screen, so it always returns `true` there.

```lua
local window = require('haylen.window')

print('Fullscreen:', window.fullscreen())
```

#### window.setFullscreenAsync(enabled, options)

Switches between fullscreen and a window, and returns a Varn promise that resolves on a later frame, with nothing once the window is in that mode, so `window.fullscreen()` reports the new mode from then on. A desktop such as macOS animates the window into its mode, and the promise waits for the end of that animation. Nothing changes when the window already is in that mode on that display. A call that comes while the window has not finished the change of an earlier call replaces it, and the promise of the earlier call rejects with the code `'denied'`. Every change, from the app or from the player, publishes the event `windowFullscreenChanged` on the next frame. A platform that refuses the change rejects the promise with a [failure](system.md#failures) of the code `'denied'`, such as a browser without a click, a tap or a key of the person shortly before, or of the code `'unsupported'` with the reason, such as a phone that cannot move its window to another display. The engine logs each reason once, and a rejection that nothing awaits never stops the app.

The table `options` is optional. Its `display` and `mode` go only with `true`, and choose where and how the window goes fullscreen. Without them, the window covers the display that shows it, at the mode that the desktop runs in. A call that its owner or its cancellation gives up rejects with the message `The call "window.setFullscreenAsync" was cancelled.`, while the request to the system goes on, since the system cannot take it back.

| Option | Default | Meaning |
| --- | --- | --- |
| `display` | The display of the window | The id of the display to cover, from [`display.list()`](display.md#displaylist). A desktop window moves there first. |
| `mode` | none | A mode of the display, such as one of the `modes` of `display.list()`, which makes the fullscreen exclusive: the display runs in that mode while the window holds it, and goes back to its own mode when the window leaves fullscreen. It needs `width` and `height` in pixels, and `refreshRate` picks the rate, the highest rate of the size without it. |
| `owner` | the [default owner](events.md#owners) | A table or a userdata that gives the call up when it ends first. The promise then rejects with the code `cancelled`, which never stops the app. |
| `cancel` | none | A `Cancellation` that gives the call up when [`haylen.newCancellation`](haylen.md#haylennewcancellation) cancels it first, as the owner does. |

Exclusive fullscreen works on macOS, Windows and Linux. On the web the page puts the element that holds the canvas in fullscreen, so the fields and the views of plugins stay over the app. A page covers another screen once the person lets it see every screen through [`display.requestEveryScreenAsync()`](display.md#displayrequesteveryscreenasyncoptions). Browsers allow fullscreen only shortly after a click, a tap or a key of the person, so the `fullscreen` key of `haylen.json` leaves a page as it is when it loads, and browsers have no modes. Phones, tablets and TVs keep the window on its display in the mode that the system picks, and another display or a mode answers `'unsupported'` there. The window of an Android app always fills the screen, so `true` resolves at once and `false` rejects with the code `'unsupported'`.

```lua
local async = require('async')
local display = require('haylen.display')
local window = require('haylen.window')

local function toggleFullscreen()
    async.spawn(function()
        local _, message = window.setFullscreenAsync(not window.fullscreen()):await()
        if message then
            print(message)
        end
    end)
end

-- Cover the second display in its first mode, which the display runs in until the window leaves fullscreen.
local function playOnSecondDisplay()
    local second = display.list()[2]
    if second then
        window.setFullscreenAsync(true, {display = second.id, mode = second.modes[1]})
    end
end

toggleFullscreen()
playOnSecondDisplay()
```

#### window.resizable()

Returns `true` when the player can resize the window. It starts as `window.resizable` of `haylen.json`.

```lua
local window = require('haylen.window')

print('Resizable:', window.resizable())
```

#### window.setResizable(enabled)

Lets the player resize the window, or keeps it at its current size. The setting survives a switch to fullscreen and back. Windows that always fill the screen, on Android, iOS, tvOS and the web, ignore it and keep reporting the value that was set.

```lua
local window = require('haylen.window')

-- A pixel art game keeps its window at an exact multiple of its resolution.
window.setResizable(false)
```

#### window.setTitle(title)

Sets the title of the window. On the web it sets the title of the document. Bytes of `title` that are not UTF-8 show as U+FFFD, the character that the UI draws for them too.

```lua
local window = require('haylen.window')

window.setTitle('Haylen Island - Day 3')
```

### Mouse and cursor

#### window.setCursor(name)

Sets the shape of the mouse cursor over the window. An unknown name raises a bad argument error, such as `bad argument #1 to 'setCursor' (unknown value 'spinning')`.

| Name | Cursor |
| --- | --- |
| `'default'` | The default cursor of the platform. |
| `'arrow'` | An arrow. |
| `'iBeam'` | The bar of text input. |
| `'crosshair'` | A crosshair. |
| `'pointingHand'` | The hand of links and buttons. |
| `'resizeHorizontal'` | Arrows to the left and the right. |
| `'resizeVertical'` | Arrows up and down. |
| `'resizeDiagonalDown'` | Arrows from the top left to the bottom right. |
| `'resizeDiagonalUp'` | Arrows from the bottom left to the top right. |
| `'resizeAll'` | Arrows in four directions. |
| `'notAllowed'` | An action that is not allowed. |

```lua
local window = require('haylen.window')

local function hoverButton(hovered)
    window.setCursor(hovered and 'pointingHand' or 'default')
end

hoverButton(true)
```

#### window.cursor()

Returns the name of the cursor that shows over the window, the one of the newest request of [`window.addCursor`](#windowaddcursorname-options) that lasts, or the one that the app set with `window.setCursor`.

```lua
local window = require('haylen.window')

print('Cursor:', window.cursor())
```

#### window.mouseMode()

Returns the mode of the mouse over the window, one of the names of [`window.setMouseModeAsync`](#windowsetmousemodeasyncmode-options). It is `'normal'` until the platform grants another mode.

```lua
local window = require('haylen.window')

print(window.mouseMode())
```

#### window.mouseRaw()

Returns `true` while the mode `'locked'` holds the mouse with the option `raw` of [`window.setMouseModeAsync`](#windowsetmousemodeasyncmode-options), so `input.mouseDelta({raw = true})` reads the counts of the device. It is `false` in every other mode.

```lua
local window = require('haylen.window')

print(window.mouseRaw())
```

#### window.setMouseModeAsync(mode, options)

Puts the mouse in a mode and returns a Varn promise that resolves on a later frame, with nothing once the mouse is in the mode. When the platform cannot keep the mode, the promise rejects with a [failure](system.md#failures) of the code `'denied'` or `'unsupported'` and the sentence that says why, and the mouse keeps the mode it had. An unknown name raises a bad argument error, such as `bad argument #1 to 'setMouseMode' (unknown value 'captured')`. When the platform grants an older request after a newer one, the mouse keeps the mode of the newer one.

| Mode | What it does |
| --- | --- |
| `'normal'` | The cursor shows and moves freely. Every platform grants it. |
| `'hidden'` | The cursor hides over the window and moves freely, for an app that draws its own pointer. |
| `'locked'` | The cursor hides and stays in place, and `input.mouseDelta()` of [`haylen.input`](input.md) reads how the mouse moves. It suits a camera that the mouse turns, or a paddle. |
| `'confined'` | The cursor shows and cannot leave the window, for a strategy game that scrolls when the cursor reaches an edge. |
| `'confinedHidden'` | The cursor hides and cannot leave the window, for a game that draws its own cursor and scrolls at the edges. |

The table `options` is optional, and an unknown option raises `Unknown option "<key>".`. A call that its owner or its cancellation gives up rejects with the message `The call "window.setMouseModeAsync" was cancelled.`, while the request to the system goes on, since the system cannot take it back.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `raw` | boolean | `false` | Asks the mode `'locked'` for the raw movement of the mouse, the counts of the device without the acceleration of the system, which `input.mouseDelta({raw = true})` reads. A camera that turns by the hand of the player needs it, since the same move of the hand then always turns it by the same angle. Any other mode raises `Only the mode "locked" reports the raw movement of the mouse, so the option "raw" does not go with the mode "<mode>".`. |
| `owner` | table or userdata | the [default owner](events.md#owners) | Gives the call up when the owner ends first. The promise then rejects with the code `cancelled`, which never stops the app. |
| `cancel` | `Cancellation` | none | Gives the call up when [`haylen.newCancellation`](haylen.md#haylennewcancellation) cancels it first, as the owner does. |

Without `raw`, a locked mouse moves as the pointer of the system would, with its acceleration, wherever the platform tells the two apart. A system gives one of the two movements at a time, so while the lock holds with `raw`, `input.mouseDelta()` follows the counts of the device too, except on macOS, whose moves keep the acceleration of the system next to the counts that GameController reports.

A mode that holds the pointer, `'locked'`, `'confined'` or `'confinedHidden'`, lets it go while the window has no focus, as the system does, and holds it again once the window gets the focus back. A browser holds it again at the next click on the page. The error screen puts the mouse back in the mode `'normal'`, and an app that restarts starts with the mouse in the mode `'normal'`, the cursor in its default shape and the on-screen keyboard hidden.

| Platform | What it answers |
| --- | --- |
| macOS, Windows, Linux | Every mode, and the raw movement of a locked mouse. Windows reads it through raw input, Linux through XInput2 on X11 and the relative pointer of Wayland, and macOS through GameController. |
| Web | `'normal'`, `'hidden'` and `'locked'`. A browser locks the pointer only during a click or a key of the person, at once or at the next one, and the promise rejects with the code `'denied'` when the browser refuses it, or when no lock comes within 5 seconds in a browser whose request returns no promise. The option `raw` asks the browser for the option `unadjustedMovement` of the Pointer Lock API, and a browser without it rejects with the code `'unsupported'` and keeps the lock before it. The modes `'confined'` and `'confinedHidden'` reject with the code `'unsupported'`, since a browser keeps no pointer inside a page. |
| iPadOS, Mac Catalyst | `'normal'` and `'hidden'`, which hides the pointer of a mouse or a trackpad over the app. The system locks the pointer only while a mouse or a trackpad is connected and the window of the app fills the screen with no other app beside it, so `'locked'` rejects with the code `'denied'` when the system does not lock it within a second. A locked pointer reports the counts of the device through GameController, so `raw` changes nothing there. The modes `'confined'` and `'confinedHidden'` reject with the code `'unsupported'`, since the system keeps no pointer inside the window of an iPad app. |
| Android | `'normal'`, `'hidden'`, which shows no cursor for a mouse over the app, and `'locked'`, which captures the pointer, whose clicks then reach the app as the buttons of the mouse instead of touches. A captured pointer reports the counts of the device, so `raw` changes nothing there. Android captures the pointer only while the window of the app has the focus. The modes `'confined'` and `'confinedHidden'` reject with the code `'unsupported'`, since Android keeps no pointer inside a window. |
| iOS on iPhone, tvOS, visionOS | `'normal'`. Every other mode rejects with the code `'unsupported'`, since an iPhone, an Apple TV and an Apple Vision Pro have no pointer that an app controls. |

```lua
local async = require('async')
local input = require('haylen.input')
local scene = require('haylen.scene')
local window = require('haylen.window')

local aim = {x = 0, y = 0}

scene.push({
    enter = function(self)
        async.spawn(function()
            local _, refusal = window.setMouseModeAsync('locked', {raw = true}):await()
            if refusal then
                print(refusal)
            end
        end)
    end,
    update = function(self, dt)
        local dx, dy = input.mouseDelta({raw = true})
        aim.x = aim.x + dx * 0.002
        aim.y = aim.y + dy * 0.002
    end,
})
```

#### window.hasPointerDevice()

Returns `false` on a device that the player cannot point at, an Apple TV or an Android TV, where a remote or a gamepad moves the focus instead. It returns `true` everywhere else. On such a device the UI shows its focus ring from the start.

```lua
local window = require('haylen.window')

local hint = window.hasPointerDevice() and 'Click to start' or 'Press select to start'
print(hint)
```

#### window.hasKeyRepeats()

Returns `true` where a held key of the keyboard repeats as `keyDown` events whose `repeat` is `true`, at the delay and the rate of the settings of the system: on macOS, Windows, Linux, the web and Android. The UI applies each repeat once, so a held Backspace deletes at the pace of the system at any frame rate. It returns `false` on iPhones, iPads, Mac Catalyst windows, the Apple TV and Apple Vision Pro, whose hardware keyboards report presses and releases alone, so the UI repeats a held key itself there.

```lua
local window = require('haylen.window')

print(window.hasKeyRepeats())
```

#### window.hasEdgeBack()

Returns `true` where the screens of the system go back as a finger drags them from the edge, on iPhones and iPads. The [stacks of the navigation](../ui/navigation.md#back-from-the-edge) do the same there unless the app says otherwise. It returns `false` everywhere else, also on Android, which keeps that gesture for its own back.

```lua
local window = require('haylen.window')

print(window.hasEdgeBack())
```

### Keyboard

#### window.setKeyboardVisible(visible)

Shows or hides the plain on-screen keyboard. Use it for an app that takes typing without a text field of the UI, such as a typing game. The keyboard opens through the same native text input as the text fields of [`haylen.ui`](ui.md), with an empty field of its own. So phones, tablets, TVs and browsers show their keyboard, and input methods work. The system takes text only while a text field edits or this keyboard is open, so an app that reads typing itself opens it, also on desktops.

- Typed text arrives as `character` inputs to the listeners of [`input.on`](input.md#inputontype-fn-options), and through `input.text()` of `haylen.input`.
- A correction erases with `backspace` key events and types again.
- Return, tab and escape arrive as the key events `enter`, `tab` and `escape`.
- Text that the input method still composes arrives once it is committed.
- A text field that edits keeps the native input meanwhile. The keyboard of the app opens once the field finishes, and `window.setKeyboardVisible(false)` while a field edits leaves the field editing. The [text input guide](../ui/text-input.md#one-native-input-for-every-editor) explains the rules.

Desktop apps type with the physical keyboard and show no keyboard on screen, but they still take text only while it is open. Safari on iOS opens the keyboard only from a tap, so there a text field of the UI is the reliable way to type. The [text input guide](../ui/text-input.md) describes each platform.

```lua
local window = require('haylen.window')

local nameField = {text = '', editing = false}

local function beginEditing()
    nameField.editing = true
    window.setKeyboardVisible(true)
end

local function endEditing()
    nameField.editing = false
    window.setKeyboardVisible(false)
end

beginEditing()
endEditing()
```

### Orientation and system bars

#### window.orientation()

Returns the orientation of the screen, `'landscape'` or `'portrait'`. Phones, tablets and mobile browsers report the way the screen is turned. Desktop windows, Mac Catalyst windows and TVs always count as landscape. The event `windowOrientationChanged` announces every change.

```lua
local window = require('haylen.window')

if window.orientation() == 'portrait' then
    print('The menu stacks its buttons.')
end
```

#### window.lockOrientationAsync(orientation, options)

Keeps the screen in `'landscape'` or `'portrait'`, or lets it turn freely again with `'any'`. The key `orientation` of `haylen.json` is the lock that every app starts with, and this function changes it while the app runs. It returns a Varn promise that resolves on a later frame, with nothing once the window turned to an orientation of the lock, or at once for `'any'`. A platform that keeps the orientation of the window itself rejects the promise with a [failure](system.md#failures) of the code `'unsupported'` and the reason, and the engine logs each reason once, so a rejection that nothing awaits never stops the app. An unknown name raises a bad argument error.

- iPhones turn the screen right away, and Android phones take the lock.
- iPads and Android on a large screen turn and resize the window of every app with the device and the person, so they refuse the lock and the promise rejects. An app of one orientation still runs in every window, as the [orientation guide](../platform/orientation.md#tablets-turn-and-resize-every-window) describes.
- Browsers lock through the Screen Orientation API, which usually works only for a fullscreen page on a phone or a tablet, and reject the promise elsewhere. The page asks again whenever it enters fullscreen, and a phone or a tablet that holds the page the other way meanwhile shows the turn screen of the page until the device turns, while the app runs under it, as the [build guide](../tools/build.md#runtime-api) describes for `onTurnDevice`.
- Desktop windows, Mac Catalyst windows, TVs and Apple Vision Pro do not turn, so the promise rejects.

The table `options` is optional, and an unknown option raises `Unknown option "<key>".`. A call that its owner or its cancellation gives up rejects with the message `The call "window.lockOrientationAsync" was cancelled.`, while the request to the system goes on, since the system cannot take it back.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `owner` | table or userdata | the [default owner](events.md#owners) | Gives the call up when the owner ends first. The promise then rejects with the code `cancelled`, which never stops the app. |
| `cancel` | `Cancellation` | none | Gives the call up when [`haylen.newCancellation`](haylen.md#haylennewcancellation) cancels it first, as the owner does. |

```lua
local async = require('async')
local window = require('haylen.window')

-- A minigame played in portrait, and the menu back in any orientation.
async.spawn(function()
    local _, refusal = window.lockOrientationAsync('portrait'):await()
    if refusal then
        print('The minigame fits into the window as it is.')
    end
end)
window.lockOrientationAsync('any')
```

#### window.statusBar()

Returns how the status bar of a phone or a tablet shows over the top of the app. The value `'hidden'` hides it. The values `'auto'`, `'light'` and `'dark'` show it with the content color of the system theme, with light content or with dark content. The key `window.statusBar` of `haylen.json` sets it when the app starts, and it is `'hidden'` by default. Platforms without a status bar keep reporting the value that was set.

```lua
local window = require('haylen.window')

if window.statusBar() ~= 'hidden' then
    print('The header sits below the status bar.')
end
```

#### window.setStatusBar(value)

Hides the status bar with `'hidden'`, or shows it with `'auto'`, `'light'` or `'dark'` content. The value `'auto'` takes dark content in the light theme of the system and light content in its dark theme. Light content suits a dark background, and dark content suits a light one. An unknown name raises a bad argument error.

- iPhones and iPads show it through the view controller of the window. UIKit also hides it in landscape on an iPhone.
- Android shows it over the app, which keeps drawing from edge to edge. The activity gives the status bar and the navigation bar no color of their own on every version of Android, so the drawing of the app shows behind them, as Android 15 and later always do. A hidden status bar shows for a while after a swipe from the top edge, like the [navigation bar](#windownavigationbarvisible).
- Desktops, Mac Catalyst, TVs and browsers ignore it. The status bar of a browser belongs to the browser.

The [safe area](viewport.md#viewportsaferect) leaves the status bar out while it shows. So UI anchored to the safe area moves below it, and the event `windowSafeAreaChanged` reports the change.

```lua
local window = require('haylen.window')

-- The light header of a shop shows the clock in dark content, and a dark game hides it.
window.setStatusBar('dark')
window.setStatusBar('hidden')
```

#### window.statusBarColor()

Returns the color that the engine paints behind the status bar, as a `Color`, or `nil` while it paints none and the app shows what it draws there. The key `window.statusBarColor` of `haylen.json` sets it when the app starts.

```lua
local window = require('haylen.window')

print(window.statusBarColor())
```

#### window.setStatusBarColor(color)

Paints `color` behind the status bar while the status bar shows, over everything the app drew there. The value `nil` stops the painting. The status bar of current iPhones, iPads and Android devices has no background of its own, since the app draws under it. So on every platform with a status bar, the engine paints the color over the part of the visible area that the status bar covers. Where the letterbox bars of the [design scaling](viewport.md) cover the top of the screen, the clear color of the bars shows behind the status bar instead.

```lua
local window = require('haylen.window')

window.setStatusBar('light')
window.setStatusBarColor('#FF1E2A44')
window.setStatusBarColor(nil)
```

#### window.navigationBarVisible()

Returns whether the navigation bar of Android shows. The navigation bar holds the buttons for back, home and the recent apps, or the handle of the gestures. The key `window.navigationBar` of `haylen.json` sets it when the app starts, and it is `false` by default, so an app takes the whole screen. Platforms without a navigation bar keep reporting the value that was set.

```lua
local window = require('haylen.window')

if window.navigationBarVisible() then
    print('The buttons of the system show beside the app.')
end
```

#### window.setNavigationBarVisible(visible)

Shows the navigation bar with `true`, or hides it with `false`. A value that is not a boolean raises a bad argument error.

- Android hides the bar in its immersive mode. The first swipe from an edge shows the hidden bars over the app for a moment and still reaches the app, and the bars leave again by themselves. Home and back act on a second swipe while the bars show. The first time an app enters this mode, Android tells the person how to show the bars.
- A bar that shows lies over the app, which keeps drawing from edge to edge under it. Android puts a translucent background behind the buttons, and none behind the handle of the gestures.
- Android shows the bar under the software keyboard while the keyboard is open, and hides it again once the keyboard closes. A dialog or another app changes nothing for the app either: the bar is hidden again as soon as the app is back in front. The splash screen that the system draws before the process of the app starts always shows the bars, as the [distribution guide](../tools/distribution.md#splash-screens) explains.
- An app that people leave and go back in all the time may show the bar, so home and back act on the first swipe.
- iPhones and iPads have no navigation bar. [`window.setSystemGestures`](#windowsetsystemgesturesvalue) decides about their home indicator. Desktops, Mac Catalyst, TVs, watches, Apple Vision Pro and browsers ignore it too.

The [safe area](viewport.md#viewportsaferect) leaves the bar out while it shows, and gives its room to the app while it is hidden. The cutouts of the screen stay out of the safe area in both cases. The event `windowSafeAreaChanged` reports the change.

```lua
local window = require('haylen.window')

-- A page of settings shows the buttons of the system, and the game around it takes the whole screen.
window.setNavigationBarVisible(true)
window.setNavigationBarVisible(false)
```

### System gestures

Phones and tablets take some swipes that start at an edge of the screen for the system. A swipe up from the bottom edge goes to the home screen, and on Android a swipe in from a side edge goes back. A game with controls near the edges loses the game when a thumb slides off a control. On iPhones, iPads, Mac Catalyst, the Apple TV and Apple Vision Pro, the system also keeps gestures on some buttons of a gamepad. The [input guide](../input/input.md#system-gestures-at-the-edges) explains when to use each choice.

#### window.systemGestures()

Returns how the system gestures at the edges of the screen answer a swipe. The key `window.systemGestures` of `haylen.json` sets it when the app starts, and it is `'system'` by default. Platforms without such gestures keep reporting the value that was set.

```lua
local window = require('haylen.window')

print('System gestures:', window.systemGestures())
```

#### window.setSystemGestures(value)

Decides how the system gestures at the edges of the screen answer a swipe. An unknown name raises a bad argument error.

| Value | What it does |
| --- | --- |
| `'system'` | The gestures act on the first swipe, as the system does for every app, and the home indicator shows. It suits apps such as a shop or a reader. |
| `'deferred'` | The first swipe from an edge reaches the app, and the system acts only on a second swipe. The buttons of a gamepad reach the app without waiting for the gestures of the system. It protects a game with controls at the edges or on a gamepad. |
| `'autoHideIndicator'` | The gestures act on the first swipe, and the home indicator hides until the person touches the screen. It suits videos and cutscenes. |

Each platform does this.

- iPhones and iPads answer through the view controller of the window. With `'deferred'`, every edge defers its gesture, so the first swipe up from the bottom only wakes the home indicator, and the first swipe down from the top only shows a tab for the notification and control centers. With `'autoHideIndicator'`, the home indicator fades out a few seconds after the last touch. A native screen of a plugin that covers the app decides for itself while it shows.
- Android keeps the back gesture off the lowest 200 dp of each side edge with `'deferred'`, which is the most that Android lets an app keep, so every swipe there reaches the app, while a swipe higher on the edge still goes back. The other two values leave the edges to the system. Whether a gesture acts on the first swipe depends on the navigation bar: while [`window.navigationBarVisible()`](#windownavigationbarvisible) is `true`, home and back act at once, and while the bar is hidden, the first swipe only shows it for a moment. No value shows or hides the bar.
- iPhones, iPads, Mac Catalyst, the Apple TV and Apple Vision Pro also apply it to the buttons of gamepads that the system uses for itself, such as Options, whose long press takes a screenshot. With `'deferred'`, the engine asks the system to leave those buttons to the app. With the other two values, the system looks for its gesture first, so a short press reaches the app late and a long press never does. The system may still keep a button, and the Menu button of a gamepad on the Apple TV always keeps the gestures of the system, since it leaves the app from its root screen.
- Desktops and browsers ignore it, and so does the screen of Mac Catalyst, of TVs and of Apple Vision Pro. Desktops and TVs have no gestures at the edges. Windows only lets a fullscreen window turn the swipes of a touch screen off for good, which none of the values asks for. A page has no say over the gestures of the system and the browser.

```lua
local window = require('haylen.window')

-- A level with a virtual stick at the left edge, a menu with the gestures of the system and a cutscene without the home indicator.
window.setSystemGestures('deferred')
window.setSystemGestures('system')
window.setSystemGestures('autoHideIndicator')
```

### Back button

#### window.backLeavesApp()

Returns whether the back button of the platform leaves the app. It is `true` when the app starts.

```lua
local window = require('haylen.window')

print(window.backLeavesApp())
```

#### window.setBackLeavesApp(enabled)

Decides whether the back button of the platform leaves the app. That button is the Menu button of the Apple TV remote and the Back button of Android. Other platforms have no such button, so the setting changes nothing there.

Apple and Google ask that back leaves the app from its root screen. There the Apple TV goes back to its home screen, and Android closes the app. An app that another app launched always keeps the press, which reaches it as the escape key, and leaves only through the hold that [`haylen.launch`](haylen.md#haylenlaunchpath-options) lists. So an app keeps the default on its root screen, and sets `false` on the screens that back returns from. The press then reaches the app as the escape key, which the UI reads as `uiCancel`. While a popup or a dialog of the UI is open, or the [navigation](../ui/navigation.md#the-system-back) of the UI has somewhere to go back to, the app keeps the press either way, and the press closes the popup or goes back. So an app built on the navigation never changes this setting. On Android 13 and later the system plays its predictive back animation only when back leaves the app. On Android, back stays with the app while it starts, from the launch of the activity or the start of the app until the first frame of the app played, in which the scenes it pushed as it started enter, so a press during the splash screen reaches the app as the escape key instead of closing it before the app could take back.

```lua
local scene = require('haylen.scene')
local ui = require('haylen.ui')
local window = require('haylen.window')

local Shop = {}
Shop.__index = Shop

function Shop:enter()
    window.setBackLeavesApp(false)
    self.gui = ui.mount(ui.column{onCancel = function() scene.pop() end, ui.button{text = 'Buy', autofocus = true}})
end

function Shop:exit()
    self.gui:close()
    window.setBackLeavesApp(true)
end

scene.push(setmetatable({}, Shop))
```

### Screen saver and sleep

#### window.keepScreenOn()

Returns whether the app keeps the screen on. It starts as `window.keepScreenOn` of `haylen.json` says, `false` by default.

```lua
local window = require('haylen.window')

print('Screen kept on:', window.keepScreenOn())
```

#### window.setKeepScreenOnAsync(enabled, options)

Keeps the screen on while the app shows, or leaves it to the settings of the system again. While it is `true`, the screen saver of a desktop or an Apple TV does not start, an iPhone or an iPad does not lock and an Android device does not turn its screen off. The input of game controllers does not count as activity for iOS, tvOS and desktops, so an app that players drive with them keeps the screen on while they play, and so does an app that plays a cutscene or runs a long task without input. iOS, tvOS and Mac Catalyst turn the idle timer of the app off, macOS, Windows and Linux hold off the screen saver of the desktop, Android keeps the screen of the activity on, and a browser keeps it on through its Screen Wake Lock API while the page shows. The browser releases that lock whenever the page hides, and the page takes it again each time it shows while the app keeps the screen on. The function returns a Varn promise that resolves on a later frame, with nothing once the screen stays on or follows the system again. A browser that refuses the lock, such as for a page that hides or a device that saves battery, rejects it with a [failure](system.md#failures) of the code `'denied'`, and a browser without the API rejects it with the code `'unsupported'`, while the app runs on with the screen of the system. The setting ends with the app, and a restarted app starts with the value of `haylen.json` again.

The table `options` is optional, and an unknown option raises `Unknown option "<key>".`. A call that its owner or its cancellation gives up rejects with the message `The call "window.setKeepScreenOnAsync" was cancelled.`, while the request to the system goes on, since the system cannot take it back.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `owner` | table or userdata | the [default owner](events.md#owners) | Gives the call up when the owner ends first. The promise then rejects with the code `cancelled`, which never stops the app. |
| `cancel` | `Cancellation` | none | Gives the call up when [`haylen.newCancellation`](haylen.md#haylennewcancellation) cancels it first, as the owner does. |

```lua
local window = require('haylen.window')

-- The race plays with a game controller, so the screen stays on until it ends.
local function startRace()
    window.setKeepScreenOnAsync(true)
end

local function endRace()
    window.setKeepScreenOnAsync(false)
end

startRace()
endRace()
```

### Frame rate

#### window.frameRate()

Returns the frames per second that the app aims for, or `nil` for a frame at every refresh of the display. It starts as `window.frameRate` of `haylen.json` says, which an app leaves out for every refresh. On a [dedicated server](../network/dedicated-server.md#ticks) it returns the ticks in each second, and the option `--tick-rate` of the server wins over the rate that the app sets. In an [embedded app](../platform/embedded-apps.md) it returns the rate of the app around it while that one is slower.

```lua
local window = require('haylen.window')

print('Frame rate:', window.frameRate() or 'every refresh')
```

#### window.setFrameRate(framesPerSecond)

Aims for `framesPerSecond` frames per second, from 1 to 1000, or for a frame at every refresh of the display with `nil`, at the highest refresh the display has. A calm screen, such as a menu, a card game or a puzzle, saves battery at 30 frames per second, and a fast game takes every refresh of a display of 120 hertz. The [frame rate guide](../core/architecture.md#frame-rate) explains how each platform paces the frames:

- The displays of iPhones, iPads and Android devices slow down to the rate where they can.
- Every platform plays a frame every few refreshes when the display refreshes faster, so the frames average the rate.
- A rate above the refresh of the display plays every refresh while [`window.vsync()`](#windowvsync) is on, and caps the frames of a window without vsync.

The rate ends with the app, and a restarted app starts with the value of `haylen.json` again. A rate out of range raises `The frame rate <rate> is out of range. It is from 1 to 1000 frames per second. Leave it out for a frame at every refresh of the display.`.

```lua
local display = require('haylen.display')
local window = require('haylen.window')

-- The menu needs few frames, and the race takes every refresh of the display.
local function openMenu()
    window.setFrameRate(30)
end

local function startRace()
    window.setFrameRate(nil)
    local shown = display.list()[1]
    print('The display refreshes at', shown.refreshRate, 'hertz')
end

openMenu()
startRace()
```

#### window.vsync()

Returns whether the frames wait for the refresh of the display before they show. It starts as `window.vsync` of `haylen.json` says, `true` by default.

#### window.setVsync(enabled)

Turns the wait for the refresh of the display on or off, for the window and the [outputs](display.md) of the app, from the next frame. With the wait, every frame shows whole. Without it, a frame shows as soon as it is ready, so the app feels a little quicker, but fast motion may tear: the top of the screen shows one frame and the bottom the next. On Windows and Linux, an app without the wait also draws as many frames as it can, which heats a laptop and drains its battery, so cap them with [`window.setFrameRate`](#windowsetframerateframespersecond).

| Platform | Without the wait |
| --- | --- |
| Windows | Frames show at once, and tear where the display allows it. |
| macOS and Mac Catalyst | A frame shows as soon as the GPU finished it, while the display still starts one frame at each refresh. |
| Linux and Android | Frames show at once, or replace the one that waits, where the graphics API of the window offers it. Elsewhere they still wait, and with Vulkan the log says so once. |
| iPhone, iPad, Apple TV, Apple Vision Pro and browsers | The system always waits, and the call changes nothing on the screen. |

The choice ends with the app, and a restarted app starts with the value of `haylen.json` again.

```lua
local window = require('haylen.window')

-- The settings of a game let the player choose between whole frames and the quickest answer.
local function setQuickFrames(quick)
    window.setVsync(not quick)
    window.setFrameRate(quick and 240 or nil)
end

setQuickFrames(true)
print(window.vsync()) -- false
```

### Requests of other owners

The screen, the orientation, the status bar, the navigation bar, fullscreen, the mouse, the cursor and the frame rate belong to the whole device, and the app shares them with its plugins and the parts of the app that need one for a while, such as a video player that keeps the screen on or a map view that holds the landscape orientation while it shows. The functions that set them, such as `window.lockOrientationAsync` and `window.setKeepScreenOnAsync`, set the values of the app. The functions of this section add a request of an owner instead, which lasts until the owner ends or its [`Connection`](signal.md#connection) disconnects. The window combines the values of the app and the requests by one rule for each resource:

| Resource | Rule |
| --- | --- |
| Screen kept on | The screen stays on while the app or any request keeps it on. |
| Frame rate | The fastest rate that the app or a request asks for wins, and `0`, a frame at every refresh, is the fastest. |
| Orientation lock, status bar, navigation bar, fullscreen, mouse mode and cursor | The newest request that lasts decides, and the value of the app comes back once no request lasts. |

While a request decides a resource, a call of the app that asks for another value keeps that value for later, and the calls that return a promise reject it with the code `'denied'` and the sentence that a request decides the resource. A request that the platform does not grant, such as an orientation lock on a system that keeps the orientation of the window itself, writes the reason to the log.

Every function takes an optional table of options, and an unknown option raises `Unknown option "<key>".`.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `owner` | table or userdata | the [default owner](events.md#owners) | Ends the request when the owner ends. |

#### window.addKeepScreenOn(options)

Keeps the screen on while the request lasts, as [`window.setKeepScreenOnAsync`](#windowsetkeepscreenonasyncenabled-options) does, and returns its `Connection`.

#### window.addFrameRate(framesPerSecond, options)

Asks for a frame rate while the request lasts, from 1 to 1000 or `nil` for every refresh, as [`window.setFrameRate`](#windowsetframerateframespersecond) takes it, and returns its `Connection`. A rate outside that range raises the error of `window.setFrameRate`.

#### window.addOrientationLock(orientation, options)

Locks the screen in `'landscape'` or `'portrait'`, or lets it turn with `'any'`, while the request lasts, as [`window.lockOrientationAsync`](#windowlockorientationasyncorientation-options) does, and returns its `Connection`.

#### window.addStatusBar(value, options)

Shows the status bar as `'auto'`, `'light'` or `'dark'`, or hides it with `'hidden'`, while the request lasts, as [`window.setStatusBar`](#windowsetstatusbarvalue) does, and returns its `Connection`.

#### window.addNavigationBar(visible, options)

Shows the navigation bar with `true`, or hides it with `false`, while the request lasts, as [`window.setNavigationBarVisible`](#windowsetnavigationbarvisiblevisible) does, and returns its `Connection`.

#### window.addFullscreen(enabled, options)

Covers the display at the mode that the desktop runs in, or leaves fullscreen with `false`, while the request lasts, as [`window.setFullscreenAsync`](#windowsetfullscreenasyncenabled-options) does, and returns its `Connection`.

#### window.addMouseMode(mode, options)

Puts the mouse in one of the modes of [`window.setMouseModeAsync`](#windowsetmousemodeasyncmode-options) while the request lasts, and returns its `Connection`. The table `options` also takes `raw`, a boolean that asks the mode `'locked'` for the raw movement of the mouse, as `window.setMouseModeAsync` does.

#### window.addCursor(name, options)

Shows one of the cursors of [`window.setCursor`](#windowsetcursorname) while the request lasts, and returns its `Connection`.

```lua
local window = require('haylen.window')

-- A cutscene holds the landscape orientation, hides the status bar, keeps the screen on and plays at 60 frames per second, and every request ends with the cutscene.
local Cutscene = {}

function Cutscene.play()
    local cutscene = {}
    window.addOrientationLock('landscape', {owner = cutscene})
    window.addStatusBar('hidden', {owner = cutscene})
    window.addKeepScreenOn({owner = cutscene})
    window.addFrameRate(60, {owner = cutscene})
    return cutscene
end

Cutscene.play()
```

### Redraw

#### window.redraw()

Returns when the app updates and draws, `'always'` or `'onChange'`. It starts as `window.redraw` of `haylen.json` says, `'always'` by default.

```lua
local window = require('haylen.window')

print('Redraw:', window.redraw())
```

#### window.setRedraw(value)

Decides when the app updates and draws. An unknown name raises a bad argument error.

| Value | What it does |
| --- | --- |
| `'always'` | Every frame runs the updates of the scenes, the autoloads and the plugins and draws the screen again. It suits games, whose world moves in every frame. |
| `'onChange'` | Only the frames that something changed in update and draw, and the other frames leave the picture of the last one on the screen, which saves the GPU and the battery. It suits apps of forms, lists and pages, such as a shop, a reader or a settings screen. |

An app that redraws on change still plays a frame at every refresh of the display, so input reaches it at once, and its timers, its event loop and the replies of the platform go on in every frame. A frame updates and draws when input or another event reaches the app, a timer fires, a tween plays, the scenes change, an asset or a reply arrives, the window changes, the UI or another part of the engine moves by itself, such as a list that glides, a video that plays or particles that live, or the app asks with [`window.requestRedraw`](#windowrequestredrawoptions), and a couple of frames after each such frame draw too, so the UI settles. The [architecture guide](../core/architecture.md#redraw-on-change) lists every reason and what each platform does. Code that moves something by itself in an `update` hook draws only in those frames, so a game keeps `'always'`. The value ends with the app, and a restarted app starts with the value of `haylen.json` again.

```lua
local window = require('haylen.window')

-- The menus and the shop of a game redraw on change, and the levels draw every frame.
local function openShop()
    window.setRedraw('onChange')
end

local function startLevel()
    window.setRedraw('always')
end

openShop()
startLevel()
```

#### window.requestRedraw(options)

Asks an app that redraws on change to update and draw the next frame, for a change that the engine cannot see, such as a value that code of the app moves by itself. An app that redraws always draws every frame anyway. The table `options` is optional, and asks for a later frame instead:

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `after` | number | `0` | The seconds to wait before the frame, zero or more. They count only while the app could draw, so they stop while the app is halted, in the background, covered or without area. |
| `owner` | table or userdata | the default owner | The owner of the request. An owner holds one request at a time, at the earliest moment that it asked for, and the request lapses once its frame comes or the owner ends. |

The frames before the moment draw nothing, so code whose picture changes at a known moment, such as a clock that shows the seconds, asks only for the frames that show a change. An `after` that is negative or not finite raises `A frame request waits for a finite number of seconds, zero or more.`, and an unknown key raises `Unknown option "<key>".`.

```lua
local window = require('haylen.window')

local clock = {seconds = 0}

-- A stopwatch that its own code moves asks for the frames that show it.
local function tick(deltaSeconds)
    clock.seconds = clock.seconds + deltaSeconds
    window.requestRedraw()
end

tick(1 / 60)

-- A clock that shows the seconds draws once each second.
local wallClock = {}

function wallClock.show()
    print(os.date('%H:%M:%S'))
    window.requestRedraw({after = 1, owner = wallClock})
end

wallClock.show()
```

### Dynamic range

#### window.dynamicRange()

Returns the range of light that the window shows, `'standard'` or `'extended'`, and `nil` or the sentence that says why the GPU device shows no extended range on this system. The key `window.dynamicRange` of `haylen.json` asks for the extended range before the app starts, since the GPU device settles it when it is made. A window of extended range shows light brighter than white on a display of high dynamic range, and everything drawn in standard range looks the same as in a window of standard range. The [RHI guide](../graphics/rhi.md#extended-range) lists the GPU devices that make it.

```lua
local window = require('haylen.window')

local range, missing = window.dynamicRange()
if range == 'standard' and missing then
    print('Standard range:', missing)
end
```

### Color space

#### window.colorSpace()

Returns the colors that the window shows, `'srgb'` or `'displayP3'`, and `nil` or the sentence that says why the GPU device shows no Display P3 on this system. The key `window.colorSpace` of `haylen.json` asks for Display P3 before the app starts, since the GPU device settles it when it is made. A window of Display P3 shows the wider red and green of a display of that space in the colors of 3D scenes, while the canvases of 2D and the UI look the same as in a window of sRGB. The [RHI guide](../graphics/rhi.md#display-p3) lists the GPU devices that make it.

```lua
local window = require('haylen.window')

local space, missing = window.colorSpace()
if space == 'srgb' and missing then
    print('Colors of sRGB:', missing)
end
```

### Folds and dual screens

Foldable phones and tablets fold their screen along a line, and dual-screen devices join two screens with a hinge. The window reports that fold, the posture the device is held in and the segments of the window on each side of the fold. An app uses them to lay its content out around the fold. It may put a map on one side and its controls on the other, or a game on the top half and its buttons on the bottom half of a tabletop. Positions are in design units, like [`viewport.safeRect`](viewport.md#viewportsaferect). The event `windowFoldChanged` announces every change, such as when the device folds, unfolds or turns, or the window moves across the hinge.

| Platform | Where the fold comes from |
| --- | --- |
| Android | Jetpack WindowManager. Its `FoldingFeature` reports the bounds, the orientation and the state of the fold, whether it separates the window and whether a hinge hides part of it, on foldable phones and tablets and on dual-screen devices. |
| Web | The Viewport Segments API, which splits the viewport into segments at the fold, and the Device Posture API, which tells whether the device is folded. Browsers that offer them include Chrome on foldable Android devices. The fold is the gap between the first two segments, so a browser that reports a posture without segments reports no fold. |
| iOS | The foldable iPhone from iOS 27.1 on. The division region that UIKit reserves in the view of the window gives the bounds of the fold, and a hinge interaction gives its state: `'halfOpened'` while the hinge is partly open, and `'flat'` otherwise. A region with an area hides what lies under it. |
| iPadOS, Mac Catalyst, tvOS, macOS, Windows, Linux | None. No iPad, Mac or TV folds, and the desktops give apps no API for the fold or the hinge of a device. The posture is always `'flat'`, and the window is one segment, unless a [simulation](#windowsetfoldsimulationvalue) replaces the fold. |

#### window.fold()

Returns the fold across the window as a table, or `nil` when no fold crosses it.

| Field | Type | Meaning |
| --- | --- | --- |
| `bounds` | `Rect2D` | The area of the fold in design units. It has no width or no height for a seamless fold, and it covers the hinge of a dual-screen device. |
| `axis` | string | `'vertical'` for a fold from the top to the bottom of the window, and `'horizontal'` for one from side to side. |
| `state` | string | `'flat'` or `'halfOpened'`. |
| `separating` | boolean | Whether the fold splits the window into two segments that content should not cross. A half opened fold and a hinge do. |
| `occluding` | boolean | Whether a hinge hides what lies under the bounds. |

```lua
local window = require('haylen.window')

local fold = window.fold()
if fold and fold.occluding then
    print('Keep the buttons out of', fold.bounds)
end
```

#### window.posture()

Returns how the device is held: `'tabletop'` with a horizontal fold half opened, `'book'` with a vertical fold half opened, and `'flat'` with a fold opened flat or without a fold.

```lua
local window = require('haylen.window')

if window.posture() == 'tabletop' then
    print('The game goes on the top half and the buttons on the bottom half.')
end
```

#### window.segments()

Returns the areas of the window on each side of a separating fold, as a list of two `Rect2D` values in design units. The left or top area comes first, and neither holds the bounds of the fold. When the fold does not separate the window, or there is no fold, the list holds the whole window.

```lua
local events = require('haylen.events')
local window = require('haylen.window')

local function layOut()
    local segments = window.segments()
    local map, controls = segments[1], segments[2] or segments[1]
    print('The map in', map, 'and the controls in', controls)
end

layOut()
events.on('windowFoldChanged', layOut)
```

#### window.foldSimulation()

Returns the simulated fold as a preset name or a table with `axis`, `state` and `hinge`, or `nil` while the device reports its own fold.

```lua
local window = require('haylen.window')

print(window.foldSimulation())
```

#### window.setFoldSimulation(value)

Replaces the fold that the device reports, to test a layout for foldable and dual-screen devices on any screen. The simulated fold lies across the middle of the window. The value `nil` goes back to the fold of the device. The option `debug.fold` of `haylen.json` sets a simulation when the app starts.

The argument `value` is a preset name, or a table with these keys:

| Key | Default | Meaning |
| --- | --- | --- |
| `axis` | `'vertical'` | `'vertical'` or `'horizontal'`. |
| `state` | `'flat'` | `'flat'` or `'halfOpened'`. |
| `hinge` | `0` | The width of the hinge in window points. A half opened fold, and a hinge wider than 0, separate the window. A hinge hides what lies under it. |

| Preset | Fold |
| --- | --- |
| `'book'` | A vertical seamless fold, half opened. |
| `'tabletop'` | A horizontal seamless fold, half opened. |
| `'flat'` | A vertical seamless fold opened flat, which does not separate the window. |
| `'dualScreen'` | A vertical hinge of 34 points between two screens, which separates the window and hides what lies under it. |

A name that is no preset raises `There is no simulated fold named "<name>". Use "book", "tabletop", "flat" or "dualScreen".`. The [errors](#errors) section lists the messages of a table with a wrong key or value.

```lua
local window = require('haylen.window')

window.setFoldSimulation('tabletop')
window.setFoldSimulation({axis = 'horizontal', hinge = 24})
window.setFoldSimulation(nil)
```

C++ code reads the fold in framebuffer pixels with `core::Engine::getFold()`. It returns a `platform::Fold` of `haylen/platform/Fold.hpp`, whose `getPosture()` and `getSegments(size)` give the posture and the segments. The function `Engine::setFoldSimulation` takes a `platform::FoldSimulation`. The platform reports its own fold through `platform::Window::getFold()`.

### Round screens

Many watches have a round screen, whose corners show nothing. The window tells whether its screen is round, and the [safe area](viewport.md#viewportsaferect) of a round screen keeps to the largest square inside its circle, so UI anchored to the safe area never falls into the corners. An app that draws a dial or a ring of buttons around the whole screen reads `window.round()` and lays out along the circle itself.

| Platform | Where the shape comes from |
| --- | --- |
| Android | `Configuration.isScreenRound()`, which Wear OS reports for a round watch. A flat edge at the bottom of the circle comes as a cutout of the display or an inset of the system, which the safe area keeps clear of too. |
| Every other platform | None. Their screens are rectangles, unless the safe area simulation `'watchRound'` of [`viewport.setSafeAreaSimulation`](viewport.md#viewportsetsafeareasimulationvalue) imitates a round watch. |

#### window.round()

Returns `true` when the screen is round, or when the simulated device of the safe area is the round watch.

```lua
local window = require('haylen.window')
local scene = require('haylen.scene')

scene.push({
    enter = function(self)
        -- A round watch shows the hours around its edge, and a square one in a grid.
        self.layout = window.round() and 'ring' or 'grid'
    end,
})
```

C++ code reads it with `core::Engine::isScreenRound()`, and the platform reports its own shape through `platform::Window::isRound()`.

### Ambient mode

A watch dims its screen when the person lowers the wrist, and keeps showing the app in its ambient mode, a low power mode of the screen. An app in the ambient mode draws a calm version of itself, such as the time and one number in gray on black, without animations. The engine plays a frame only when the mode begins, ends or changes, and when the system asks for an update, about once a minute, so the app spends almost no battery. The event `ambientChanged` announces every change, and an app that keeps moving things in the ambient mode only sees them in the next update.

| Platform | Where the mode comes from |
| --- | --- |
| Android | The ambient lifecycle observer of the library `haylen-wear` of the Android SDK, on a watch whose app links that library, which a build of the format `wear` does, as [watches and cars](../tools/distribution.md#watches-and-cars) describe. The observer holds the screen on with the permission `WAKE_LOCK`, and an app without it hears no ambient mode and logs once what is missing. The observer also tells whether the screen shows few colors in the ambient mode and whether it needs protection from burn-in. A watch app without the library hears no ambient mode. |
| Every other platform | None. The mode is never active there. |

#### window.ambient()

Returns the ambient mode as a table `{active, lowBit, burnInProtection}`. The field `active` is `true` while the screen is in the ambient mode. The field `lowBit` is `true` when the screen shows few colors in the ambient mode, so the app draws with plain colors and no anti-aliasing. The field `burnInProtection` is `true` when the screen needs protection from burn-in, so the app keeps large bright areas off the screen and moves what it shows by a few pixels in each update.

```lua
local events = require('haylen.events')
local window = require('haylen.window')
local scene = require('haylen.scene')

scene.push({
    enter = function(self)
        self.dimmed = window.ambient().active
        events.on('ambientChanged', function(event)
            -- The dial draws only the hours in gray while the watch is dimmed.
            self.dimmed = event.active
        end, {owner = self})
    end,
})
```

C++ code reads it with `core::Engine::getAmbient()`, which returns a `platform::Ambient` of `haylen/platform/Ambient.hpp`, and hears the event `core::Engine::AmbientChanged`. The platform reports its own mode through `platform::Window::getAmbient()`.

### Desktop windows

On Windows, macOS and Linux a window can drop its title bar, float above other windows, stay out of the taskbar, refuse the focus, let clicks pass through and move with the mouse. The [desktop guide](../platform/desktop.md) shows how these fit together and what each system allows.

Phones, tablets, TVs and browsers run apps in a window that fills the screen or the page. There the setters keep and report their values without changing anything, and the function `frame()` returns the screen in points. On visionOS the window floats in the space around the person, who places it and resizes it, so `frame()` returns the window in its own points and `setFrame` asks for its size alone.

Frames use desktop points, from the top left corner of the primary display, as the [desktop guide](../platform/desktop.md#desktop-points) explains.

#### window.canBeTransparent()

Returns `true` when the window opened able to be transparent. The key `window.transparent` of `haylen.json` decides it before the window opens, because it chooses how the system composes the window.

```lua
local window = require('haylen.window')

print('Can be transparent:', window.canBeTransparent())
```

#### window.transparent()

Returns `true` while the desktop shows through the transparent pixels of the window. A window that opens transparent clears to `#00000000` unless `clearColor` says otherwise, so the desktop shows wherever the app draws nothing.

```lua
local window = require('haylen.window')

if window.transparent() then
    print('The desktop shows around the hero.')
end
```

#### window.setTransparent(enabled)

Makes the window opaque, or transparent again. An opaque window shows alpha 1 everywhere, whatever the clear color and the blend modes of the app. On macOS it also gets the background and the shadow of a normal window. So a window mode that needs a regular window turns transparency off together with `window.setDecorated(true)`.

Only a window that opened transparent can turn transparent. On any other window `true` raises `The window opened opaque, so it cannot turn transparent. Set "window.transparent" in "haylen.json" to open a window that can.`.

```lua
local window = require('haylen.window')

local function showNormalWindow()
    window.setTransparent(false)
    window.setDecorated(true)
    window.setMousePassthrough('off')
end

local function showStrip()
    window.setDecorated(false)
    window.setTransparent(true)
    window.place({anchor = 'bottom', fill = 'width'})
end

showNormalWindow()
showStrip()
```

#### window.decorated()

Returns `true` while the window has a title bar and a border.

```lua
local window = require('haylen.window')

print('Decorated:', window.decorated())
```

#### window.setDecorated(enabled)

Gives the window a title bar and a border, or takes them away. The content area keeps its place and its size. A window without decorations moves through `window.startDrag()`, `window.setFrame` or `window.place`. On Windows the player cannot resize it with the mouse.

```lua
local window = require('haylen.window')

window.setDecorated(false)
```

#### window.alwaysOnTop()

Returns `true` while the window stays above normal windows.

```lua
local window = require('haylen.window')

print('Always on top:', window.alwaysOnTop())
```

#### window.setAlwaysOnTop(enabled)

Keeps the window above normal windows, or lets other windows cover it again. On macOS the window also shows on every space while it is on top.

```lua
local window = require('haylen.window')

window.setAlwaysOnTop(true)
```

#### window.showInTaskbar()

Returns `true` while the window has a taskbar button, and on macOS while the app has a Dock icon.

```lua
local window = require('haylen.window')

print('In the taskbar:', window.showInTaskbar())
```

#### window.setShowInTaskbar(enabled)

Shows the window in the taskbar and the window switcher, or leaves it out. On macOS it shows or hides the Dock icon and the menu bar of the app. A packaged macOS app that never wants a Dock icon also sets `showInTaskbar` to `false` in `haylen.json`, which keeps the icon from flashing while the app starts.

```lua
local window = require('haylen.window')

window.setShowInTaskbar(false)
```

#### window.focusable()

Returns `true` while a click on the window activates the app and gives it the keyboard.

```lua
local window = require('haylen.window')

print('Focusable:', window.focusable())
```

#### window.setFocusable(enabled)

With `false`, the window never activates the app or takes the keyboard, not even when clicked. The player keeps typing in the app they were using, while the game takes clicks. Mouse buttons and moves still reach the app, and key presses go to the other app.

```lua
local window = require('haylen.window')

window.setFocusable(false)
```

#### window.frame()

Returns the content area of the window, without its title bar and border, as a `Rect2D` in desktop points.

```lua
local window = require('haylen.window')

local frame = window.frame()
print(string.format('The window is at %d, %d.', frame.x, frame.y))
```

#### window.setFrame(frame)

Moves the content area of the window to the place of `frame` and resizes it to its size. The frame is a `Rect2D`, as `window.frame()` returns it, or a table such as `{x, y, width, height}`, in desktop points. The change reaches the app as the events `windowMoved` and `windowResized` when the window lands there. A minimized window lands there as it returns, while `window.frame()` answers the new frame at once. On visionOS the person places the window, so it asks the system for the size alone, which the system keeps within the sizes it allows, and the window, which is the one display of the app there, also publishes `displayChanged`. A width or a height that is not positive raises `bad argument #1 to 'setFrame' (positive width and height expected)`.

```lua
local window = require('haylen.window')

local area = require('haylen.display').current().workArea
window.setFrame({area.x, area:bottom() - 180, area.width, 180})
```

#### window.place(position)

Moves the window to a position that reads like `window.position` of `haylen.json`. It keeps the size of the window, unless the position fills the area. The position is one of these:

- `'center'`, the middle of the work area of the primary display.
- A point, such as `{x = 40, y = 60}`, in desktop points.
- An anchored placement, a table with these fields:

| Field | Default | Meaning |
| --- | --- | --- |
| `anchor` | `'center'` | The side or the corner the window touches: `'center'`, `'top'`, `'bottom'`, `'left'`, `'right'`, `'topLeft'`, `'topRight'`, `'bottomLeft'` or `'bottomRight'`. |
| `area` | `'work'` | `'work'` for the area without the taskbar, the Dock and the menu bar, or `'full'` for the whole display. |
| `display` | `'primary'` | `'primary'`, the id of a display, or the number of a display from `1`, in the order of [`display.list()`](display.md#displaylist). A number past the last display, or the id of a display that is not connected, places the window on the primary one. |
| `offset` | `{0, 0}` | Points added to the anchored position. |
| `fill` | `'none'` | `'width'`, `'height'` or `'both'` stretch the window across the area. |

Anchored positions land on whole points. A position that cannot be read raises an error that names the key of the position and what it needs, such as `The key "position.anchor" of "window.place" needs "center", "top", "bottom", "left", "right", "topLeft", "topRight", "bottomLeft" or "bottomRight", not "middle".`. The [errors](#errors) section lists them.

```lua
local window = require('haylen.window')

-- A strip across the bottom of the work area, just above the taskbar or the Dock.
window.place({anchor = 'bottom', fill = 'width'})
window.place({anchor = 'topRight', display = 2, offset = {-16, 16}})
```

#### window.startDrag()

Moves the window with the mouse for as long as the left button that just went down stays down. So the player drags a window without a title bar by its content. Call it while the button is still down, such as from a `mouseDown` listener of [`input.on`](input.md#inputontype-fn-options) or from the `onPress` of a touch button of [`haylen.ui`](ui.md). Do not call it from `onClick`, which runs once the button is up. The system moves the window, and the app hears the release of the button once the drag ends. In a Wayland session without X11 the compositor moves the window with that press, which it takes only while the button stays down. The function does nothing when the button is already up.

```lua
local input = require('haylen.input')
local scene = require('haylen.scene')
local window = require('haylen.window')

local Strip = {}

function Strip:enter()
    input.on('mouseDown', function(event)
        if event.button == 'left' and event.y < 40 then
            window.startDrag()
        end
    end, {owner = self})
end

scene.push(Strip)
```

#### window.mousePassthrough()

Returns where clicks pass through the window: `'off'`, `'whole'` or `'regions'`.

```lua
local window = require('haylen.window')

print('Passthrough:', window.mousePassthrough())
```

#### window.setMousePassthrough(value, options)

Lets clicks pass through the window to the desktop and the windows behind it. The argument `value` is one of these:

- `'off'` gives the whole window the mouse again.
- `'whole'` lets every click through.
- A list of regions lets clicks through everywhere except the regions, which keep the mouse for the app. A region is a `Rect2D`, a table `{x, y, width, height}` or `{x = 0, y = 0, width = 10, height = 10}`, or a polygon as a list of at least three points.

Regions are in design units by default, converted with the viewport of the moment. So an app whose layout changes, or whose window resizes, gives them again. The option `units` set to `'pixels'` takes framebuffer pixels instead of `'design'`. The key `window.mousePassthrough` of `haylen.json` starts the app with `"whole"`.

Apps usually give their regions every frame, around what the player can click. The window keeps the mouse it has while a button is down, so a press that starts over the app also ends there. While clicks pass through, the app still hears the mouse move over the window on Windows and macOS. On Linux it hears the mouse only over the regions.

A region that is neither a rectangle nor a polygon raises `A mouse passthrough region is a rectangle or a polygon, not a <type>.`. A polygon with fewer than three points raises `A mouse passthrough polygon needs at least three points.`. Another `value` raises a bad argument error, and other `units` raise an error that names the option.

```lua
local scene = require('haylen.scene')
local window = require('haylen.window')

local hero = {x = 400, y = 900, width = 96, height = 96}
local menuButton = {x = 1760, y = 960, width = 140, height = 100}

scene.push({
    update = function(self, dt)
        hero.x = (hero.x + 120 * dt) % 1920
        window.setMousePassthrough({hero, menuButton, {{0, 1060}, {1920, 1060}, {960, 1000}}})
    end,
})
```

## Events

The window publishes these events on [`haylen.events`](events.md#engine-events), which lists the data of each one.

| Event | When |
| --- | --- |
| `windowAttached`, `windowDetached` | The app got a window, or lost it while a plugin holds the engine, as [`window.attached()`](#windowattached) reads it. |
| `windowResized` | The framebuffer changed size. A window without area, such as a canvas that its page hides, publishes nothing until it has an area again. |
| `windowFullscreenChanged` | The window entered or left fullscreen. |
| `windowFocusGained`, `windowFocusLost` | The window gained or lost the keyboard focus. |
| `windowOrientationChanged` | The screen turned between landscape and portrait. |
| `windowSafeAreaChanged` | The safe area moved, such as when the status bar showed. |
| `windowFoldChanged` | The fold across the window changed, or a simulation replaced it. |
| `ambientChanged` | The ambient mode of the screen of a watch began, ended or changed, as [`window.ambient()`](#windowambient) reads it. |
| `windowCutoutsChanged` | The cutouts of the screen over the window changed, as [`viewport.cutouts()`](viewport.md#viewportcutouts) reports them. |
| `windowMoved` | The desktop window moved. |
| `windowDisplayChanged` | The window moved to another display. |

```lua
local events = require('haylen.events')
local window = require('haylen.window')

events.on('windowDisplayChanged', function()
    window.place({anchor = 'bottom', fill = 'width'})
end)
```

## Errors

These messages are raised by the functions of the module.

| Message | Cause |
| --- | --- |
| `bad argument #1 to '<function>' (boolean expected, got <type>)` | A function that takes a boolean got another value. |
| `The frame rate <rate> is out of range. It is from 1 to 1000 frames per second. Leave it out for a frame at every refresh of the display.` | The rate of `window.setFrameRate` is below 0 or above 1000. |
| `The pixel density cap <cap> is out of range. It is a positive number of framebuffer pixels in each point. Leave it out for every pixel of the display.` | The cap of `window.setMaxPixelDensity` is negative, infinite or not a number. |
| `There is no display "<id>" to go fullscreen on. The function "display.list()" lists the displays.` | The `display` of `window.setFullscreenAsync` is not connected. |
| `The display "<id>" has no mode of <width> by <height> pixels at <rate> frames per second. The modes of "display.list()" are the ones it runs in.` | The `mode` of `window.setFullscreenAsync` is not a mode of the display. |
| `A fullscreen mode needs a positive "width" and "height" in pixels.` | The `mode` of `window.setFullscreenAsync` has no size. |
| `The window of this platform stays on the display that shows it, in the mode that the system picks.` | The rejection of `window.setFullscreenAsync` with the code `'unsupported'` on a phone, a tablet or a TV that got another display or a mode. |
| `bad argument #2 to 'setFullscreenAsync' (a display or a mode only goes with true)` | The function `window.setFullscreenAsync(false, options)` got a `display` or a `mode`. |
| `A newer change of fullscreen replaced this one before the window finished it.` | The rejection of `window.setFullscreenAsync` with the code `'denied'` for a call that a later call replaced. |
| `The window closed before it finished the change of fullscreen.` | The rejection of `window.setFullscreenAsync` with the code `'denied'` for a call whose window closed first. |
| `bad argument #1 to '<function>' (unknown value '<name>')` | The functions `setCursor`, `lockOrientation`, `setStatusBar` or `setSystemGestures` got a name they do not know. |
| `The window opened opaque, so it cannot turn transparent. Set "window.transparent" in "haylen.json" to open a window that can.` | The function `window.setTransparent(true)` ran on a window that opened opaque. |
| `bad argument #1 to 'setFrame' (positive width and height expected)` | The width or the height of the frame of `window.setFrame` is not positive. |
| `The frame of the window has a number that is not finite. Give its position and its size in points of the desktop.` | A number of `window.setFrame` is infinite or not a number, such as the result of a division by zero. |
| `A Wayland compositor places every window itself, so the window of the app keeps the place that the compositor gives it in a Wayland session. Ask only for a size, at the place that "window.frame()" reports.` | The functions `window.setFrame` or `window.place` asked for another place in a Wayland session without X11. |
| `A Wayland compositor keeps every window at the level it chooses, so the window of the app cannot stay above the other windows in a Wayland session.` | The function `window.setAlwaysOnTop(true)` ran in a Wayland session without X11. |
| `A Wayland compositor lists every window in its taskbar, so the window of the app cannot leave the taskbar in a Wayland session.` | The function `window.setShowInTaskbar(false)` ran in a Wayland session without X11. |
| `The Wayland compositor announced no compositor of surfaces, so the window cannot let clicks through.` | The function `window.setMousePassthrough` ran in a Wayland session whose compositor lacks the surfaces that take an input region. |
| `The library of Wayland that the window system loaded lacks the functions of the input region of a window, so the window cannot let clicks through.` | The function `window.setMousePassthrough` ran in a Wayland session whose library of Wayland lacks the functions of the input region. |
| `The library of Wayland that the window system loaded lacks the functions that move a window, so the window cannot follow the mouse.` | The function `window.startDrag()` ran in a Wayland session whose library of Wayland lacks the functions that move a window. |
| `The key "position" of "window.place" needs "center", a point with "x" and "y" or an object with an "anchor", not <value>.` | The position of `window.place` has another form. |
| `The key "position.<key>" of "window.place" needs <what>, not <value>.` | The `anchor`, `area`, `fill`, `display`, `offset`, `x` or `y` of a position has a value it does not take, such as a `display` of `0` or an `offset` that is not a list of two numbers. |
| `The file "window.place" lacks the key "position.<key>".` | A point names its `x` without its `y`, or its `y` without its `x`. |
| `The key "position" of "window.place" has the unknown key "<key>". It takes <keys>.` | A position has a key that it does not take. An anchored placement takes `anchor`, `area`, `display`, `offset` and `fill`, and a point takes `x` and `y`. |
| `A mouse passthrough region is a rectangle or a polygon, not a <type>.` | A region of `window.setMousePassthrough` is another value. |
| `A mouse passthrough polygon needs at least three points.` | A polygon region has fewer than three points. |
| `There is no simulated fold named "<name>". Use "book", "tabletop", "flat" or "dualScreen".` | The preset of `window.setFoldSimulation` does not exist. |
| `A simulated fold is a preset name, such as "book", or an object with "axis", "state" and "hinge".` | The value of `window.setFoldSimulation` is another type. |
| `The axis of a simulated fold is "vertical" or "horizontal", not "<axis>".` | The `axis` of a simulated fold has another value. |
| `The state of a simulated fold is "flat" or "halfOpened", not "<state>".` | The `state` of a simulated fold has another value. |
| `The hinge of a simulated fold is a width of at least 0 window points.` | The `hinge` of a simulated fold is negative or not a number. |
| `Unknown key "<key>" in a simulated fold.` | A simulated fold has a key that it does not take. |
