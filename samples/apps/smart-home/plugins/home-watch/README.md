# ⌚ Home Watch

A local plugin of [Haylen Home](../../README.md) that brings a watch app, which turns the devices of each room on and off and shows the state of the home on the face of the watch. The app of an iPhone comes with an app for the Apple Watch and the app of an Android phone with one for the watches of Wear OS, both from the contribution [`companionApp`](../../../../../docs/reference/plugin-json.md#companion-apps). A companion runs without the engine, so the one of the Apple Watch is SwiftUI with a WidgetKit complication, and the one of Wear OS is Compose with a tile and a complication. The app lists the plugin in its `haylen.json` with no parameters.

The plugin uses the APIs of each platform. On Android these include the AndroidX libraries and `play-services-wearable`, the data layer of Google, which is the only way in which an app of a phone reaches its watch.

## Lua API

```lua
local log = require('haylen.log')
local watch = require('home-watch')

local lights = {on = true}

local function state()
    local device = {id = 'living.lights', kind = 'lights', name = 'Lights', on = lights.on, state = lights.on and '70%' or 'Off'}
    return {
        home = {scene = 'Arrive home', rooms = {{id = 'living', name = 'Living room', devices = {device}}}},
        glance = {scene = 'Arrive home', lightsOn = lights.on and 4 or 0, lights = 4, doorsLocked = 2, doors = 3},
    }
end

if watch.supported() then
    watch.onRequest(function(request)
        if request.device == 'living.lights' then
            lights.on = request.on
        end
        return state()
    end)
    watch.on('failed', function(failure) log.warning(failure.message) end)
    watch.share(state())
end
```

| Function | Meaning |
| --- | --- |
| `watch.supported()` | Whether the native part of the plugin runs on this platform, `true` on iPhones, iPads and Android. |
| `watch.onRequest(answer, options)` | Calls `answer(request)` for every request of the watch until `options.owner` ends, and sends the state that it returns back to the watch. The request is `{id, device, on}`. The field `device` is the id of the device to turn on or off, or `nil` when the watch only asks for the state. A request that woke the app waits for the first listener. |
| `watch.share(state)` | Shares the state with the watch after a change on the phone. The watch keeps the last one, also while its app does not run. |
| `watch.on('failed', listener, options)` | Calls `listener(failure)` with `{message}` when the watch did not take an answer or the state. |

The state is a table with two parts:

| Part | Fields |
| --- | --- |
| `home` | The active `scene` and the `rooms`, each `{id, name, devices}`. A device is `{id, kind, name, on, state}`, where `kind` is `'lights'`, `'blinds'` or `'washer'` and `state` says in a few words what the device does now. |
| `glance` | What the face of the watch shows: `scene`, `lightsOn` of `lights`, and `doorsLocked` of `doors`. |

## How a request travels

The steps are the same on both systems, and each one goes through the API that the system offers for it.

### iPhone and Apple Watch

| Step | What happens |
| --- | --- |
| Launch | The native part activates the session of WatchConnectivity in `start(with:)`, while the app launches, so the session is ready for a request that launched the app in the background. |
| Request | The watch app sends the request with `sendMessage`, which wakes the app of the phone. The native part holds the engine with the reason `'watch'`, which starts the app without a window when none runs, and sends the retained event `request`. |
| Answer | Lua changes the home and returns its state, which the native part sends to the watch. The watch confirms that it took it, and the hold ends. |
| Bound | A request that Lua leaves unanswered for 20 seconds gets the sentence `The app of the phone did not answer within 20 seconds.`, which the watch app shows, and the hold ends. |
| Lost answer | A request whose answer never reaches the watch, such as when the system ends the app of the phone in between, ends on the watch after 30 seconds with the sentence `The phone did not answer. Try again.`, so its switch works again. A device takes one request at a time. |
| Changes on the phone | The function `watch.share` updates the application context, of which the system keeps the newest one until the watch reads it. A new glance also goes out as complication data while the complication is on the face, which wakes the watch app to draw it again. |

### Android and Wear OS

| Step | What happens |
| --- | --- |
| Launch | The native part has nothing to open. Google Play services bind to its service `HomeWatchService` for each request, which starts the process of the app when none runs. |
| Request | The watch app finds the phone by the capability `home_panel`, which the module of the phone declares in `res/values/wear.xml`, and sends the request with `MessageClient.sendRequest`. The native part holds the engine with the reason `'watch'`, which starts the app without an activity when none runs, and sends the retained event `request`. |
| Answer | Lua changes the home and returns its state, which goes back as the response of the request, and the hold ends. |
| Bound | A request that Lua leaves unanswered for 20 seconds gets the sentence `The app of the phone did not answer within 20 seconds.`, which the watch app shows, and the hold ends. |
| Lost answer | A request without a response ends on the watch after 30 seconds with the sentence `The phone did not answer. Try again.`, so its switch works again. A device takes one request at a time. |
| Changes on the phone | The function `watch.share` puts the state into the data item `/home/state`, of which the data layer keeps the newest one. It brings the state to the watch also while the watch app does not run, and the watch app asks the system to draw its tile and its complication again when the glance changed. A phone without the services of Wear OS shares nothing. |

## The app of the Apple Watch

The sources of the watch app are in `watch/app` and those of the complication in `watch/widgets`. The watch app keeps the last state, so it shows the home at once when it opens, asks the phone for the newest one and says so when the phone is out of reach. It writes the glance into the app group `group.com.haylen.app.home`, which the complication reads. The app group is an entitlement of the watch app and its complication alone, so a build for a device needs the group in the developer account of the team.

## The app of Wear OS

The application module of the watch app is in `wear` and the library module of the phone in `android`. The Android backend gives the watch app the identity, the signing key, the name and the icon of the app, since the data layer connects only two apps with the same application id and the same key. The watch app keeps the last state, shows it at once when it opens and asks the phone for the newest one. It runs on Wear OS 3 and later.

| Part | What it shows |
| --- | --- |
| App | The scene and the rooms with a switch for each device. |
| Tile | The scene, the lights that are on and the doors that are locked. A tap opens the app. |
| Complication | How many lights are on, as a short text or as a ranged value. The long text also shows the scene and the locked doors. |

Each module lists the hashes of what its own dependencies download in the `verification-metadata.xml` next to its build script.

## Platforms

| Platform | What the plugin does |
| --- | --- |
| iOS | Brings the watch app and answers it. An iPad pairs with no watch, so its app gets no request. |
| Android | Brings the watch app to the build of phones and answers it. A build for watches or cars takes no companion, so the watch profile of an app leaves the plugin out. |
| Catalyst, tvOS, visionOS, macOS, web, Windows, Linux | None. The Lua API loads there, and `watch.supported()` is `false`. |
