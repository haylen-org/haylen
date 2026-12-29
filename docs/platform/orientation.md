# 🔄 Orientation

This guide explains how an app keeps its orientation on phones, tablets and the other platforms. It covers the `orientation` of `haylen.json`, the systems that turn and resize the window of every app on a tablet, how the engine keeps the design of an app of one orientation whole in every window, the turn screen, and what a lock of the orientation answers on each platform. The reference of [`haylen.window`](../lua-api/window.md#orientation-and-status-bar) lists the functions, and the reference of [`haylen.json`](../reference/haylen-json.md#design-orientation-and-timing) lists the key.

## The orientation of an app

The key `orientation` of `haylen.json` is `"landscape"`, `"portrait"` or `"any"`. A game made for a wide screen takes `"landscape"`, an app made for one hand takes `"portrait"`, and an app whose layout follows the shape of its window takes `"any"`. The design of an app of `"any"` turns with the window, so its UI lays out again like a native app.

```json
{
    "orientation": "landscape",
    "design": {"width": 1920, "height": 1080, "scaling": "expand"}
}
```

A phone keeps the window in the orientation of the app. The `Info.plist` of an iPhone app lists the orientations of `orientation`, and the manifest of an Android app asks for them, so the system turns the screen for the app and opens it in its orientation. The inner screen of the foldable iPhone shows an app that lists fewer orientations than all of them in a box.

## Tablets turn and resize every window

A tablet is different. iPadOS turns and resizes the window of every app with the device and the person, whatever orientations the app lists, and it shows apps side by side and in windows that the person resizes. Android does the same on a large screen, a display whose smallest width is 600 density-independent pixels or more, for every app that targets API level 36 or later, except a game, which the `category` of `haylen.json` marks with `"game"`. So a window of a landscape app can be tall, and only the person decides its shape.

The engine follows the official rule of both systems. The `Info.plist` of an iPad lists every orientation, as the App Store asks of every iPad app, and asks for no full screen. The engine then keeps the design of an app of `"landscape"` or `"portrait"` whole in every window:

- In a window of the shape of its orientation, the design lays out as `design.scaling` says.
- In a window of the other shape, such as a landscape app in a tall window beside another app, the whole design fits into the window, centered, with the clear color of the app around it, so nothing stretches or leaves the window. The function `viewport.scaling()` returns `'fit'` while it does.
- In a window that fills the screen in the other shape, the platform covers the app with its turn screen: the symbol of a phone in the orientation of the app between two arrows that turn it, drawn with the same lines on every platform, and the caption `Turn your device to landscape.` or `Turn your device to portrait.`, over the background of the splash, with black or white text, whichever reads better. Screen readers read the screen, and the touches and the pointer stay on it. The app runs under it, laid out as it fits, and takes its shape once the person turns the device or makes the window smaller.

An app of `"any"` lays out in every window as its shape asks, so the engine never fits it or covers it.

The engine reads the shape of the window from the system. On the web a phone or a tablet leaves it free, while the window of a computer keeps the scaling of the app in every shape. On an iPad it compares the window with its screen. On Android the activity reports whether the system leaves the shape free, from its API level, the API level that the app targets, the smallest width of the display and the category of the app, and whether the window fills the display, from the metrics of Jetpack WindowManager. A foldable device that opens its large screen changes both at once.

## Playing without turning

A web page cannot turn the screen of a phone whose rotation is locked, and the browser inside another app may never turn. So the turn screen of a page has the button `Play anyway`. In a browser that locks the screen, such as Chrome on Android, the page goes fullscreen and turns the app for the person. In any other browser the screen goes away and the app plays in the window as it is, with its whole design in the middle and the clear color around it. The turn screen comes back only once the app asks for another orientation.

An app that must not play that way hides the button in the `loader.css` of its [web page](../tools/distribution.md#changing-the-splash):

```css
#turn-play {
    display: none;
}
```

A page that hosts the runtime by itself calls `Module.haylen.playAnyway()` from its own button.

## Locking the orientation

Every app starts with the lock of the `orientation` of its `haylen.json`, on every platform. An app that starts again and an app that another app launches each take their own, and the app that launched the other one takes its own back when it returns. A screen that tells that an app did not load turns freely.

The function `window.lockOrientationAsync` changes the lock of the app. It asks the system to keep the window in an orientation while the app runs, such as for a minigame played in portrait. It returns a promise, which resolves once the system turned the window, or rejects with the code `'unsupported'` and the reason where the system keeps the orientation of the window itself.

```lua
local async = require('async')
local window = require('haylen.window')

async.spawn(function()
    local _, refusal = window.lockOrientationAsync('portrait'):await()
    if refusal then
        print('The window keeps the orientation that the person gives it.')
    end
end)
```

| Platform | What the lock does |
| --- | --- |
| iPhone | UIKit turns the screen at once, and the promise resolves once it turned. |
| iPad | iPadOS refuses it for the windows that it turns and resizes, so the promise rejects with the reason of the system. |
| Android phone | The activity takes the orientation, and the promise resolves. An activity that the system creates again while the app runs takes it too. |
| Android large screen | Android ignores it for an app that is no game, so the promise rejects. The lock holds once a foldable device closes and shows the app on its small screen. |
| Android TV | The screen stays in landscape, so the promise rejects. |
| Web | The Screen Orientation API locks a fullscreen page on a phone or a tablet, and the promise rejects where the browser refuses it. A phone or a tablet that holds the page the other way shows the turn screen of the page until the person turns it or [plays anyway](#playing-without-turning), while the app runs under it. |
| Desktops, Mac Catalyst, Apple TV and Apple Vision Pro | The window does not turn, so the promise rejects. |

The lock `'any'` lets the window turn freely again, and resolves at once on iPhones, iPads and Android. A rejection logs its reason once and never stops the app.

## Requests of other owners

The orientation lock, like the status bar, the navigation bar, fullscreen, the mouse, the cursor, the frame rate and keeping the screen on, is a resource of the device that the app shares with its plugins. The lock of the app is the `orientation` of its `haylen.json`, or the last one that `window.lockOrientationAsync` asked for, and a plugin or a part of the app that needs another lock for a while adds a request with an owner, which lasts until the owner ends. The newest request that lasts decides the lock, and the lock of the app comes back once no request lasts, while a lock of the app that a request holds rejects with the code `'denied'`. The [reference](../lua-api/window.md#requests-of-other-owners) lists the rule of every resource.

```lua
local window = require('haylen.window')

-- The map holds the landscape orientation while it shows, and the app takes its own lock back once the map closes.
local MapScreen = {}

function MapScreen.open()
    local screen = {}
    window.addOrientationLock('landscape', {owner = screen})
    return screen
end

MapScreen.open()
```

In C++, a plugin adds the request with the lifetime that it owns, and the connection ends it earlier.

```cpp
haylen::core::Connection lock = engine.getWindow().addOrientationLock(haylen::platform::Orientation::Landscape, getLifetime(), {});
```

A plugin of any language adds the same requests through the service `haylen.platform.WindowRequests` of the plugin contract, whose `addFullscreen`, `addMouseMode`, `addCursor`, `addOrientationLock`, `addStatusBar`, `addNavigationBar`, `addKeepScreenOn` and `addFrameRate` each take a struct with the owner and the value, answer like the requests of C++ and return a handle that `remove` takes before the owner ends, as the [contract reference](../reference/contract.md) lists.

```cpp
const auto requests = engine.getClient<haylen::platform::WindowRequestsClient>();
const HaylenHandle lock = requests.addOrientationLock({.owner = owner, .orientation = haylen::platform::DeviceScreenClient::Orientation::Landscape}, answer);
```

## Ports

A platform whose system turns and resizes the window of an app whatever orientations the app takes provides `haylen.platform.TurnScreen` of the plugin contract through the plugin of its runtime, which tells whether the system leaves the shape of the window free and whether the window fills its screen, and shows and hides its turn screen. The engine treats a platform without it as one whose windows take the orientations of the app, as the [ports guide](ports.md) describes.
