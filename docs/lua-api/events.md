# 📖 `haylen.events`

The module `haylen.events` is the event bus of the app. One part of the app publishes an event by name, and any other part listens to it. Neither side needs to know the other. The engine publishes its own events on the same bus, such as `appBackground`, `sceneEntered` or `gamepadConnected`, so an app hears its own events and the engine events the same way. The name of an event is a word in camelCase of letters and digits, such as `coinCollected`. Use events for news that the whole app may care about. Use [`haylen.signal`](signal.md) instead when one object owns the news, such as a player that announces its health. This page lists every function, every event of the engine and every error. The [lifecycle guide](../core/lifecycle.md) explains when the engine events happen.

```lua
local events = require('haylen.events')
```

## Functions

### events.on(name, fn, options)

Subscribes the function `fn` to the events named `name` and returns a [`Connection`](signal.md#connection). Call `connection:disconnect()` to stop listening. A name that no engine event has is an event of the app. The table `options` is optional and takes these keys.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `channel` | string | `''` | Hears only the events of this channel, which `events.emitTo` and `events.postTo` publish. The empty string hears every channel. |
| `priority` | integer | `0` | Listeners with a higher priority run first. A negative priority runs after the default one. |
| `once` | boolean | `false` | Unsubscribes after the first event that reaches the listener. Events of other channels, events that the filter rejects and events that an earlier listener consumed do not count. |
| `owner` | table or userdata | the default owner | Unsubscribes when the owner ends, as [owners](#owners) describes. |
| `filter` | function | none | Runs before `fn` with the same values. The function `fn` runs only when the filter returns a value other than `nil` or `false`. |

An unknown key raises `Unknown option "<key>".`, and the [errors](#errors) section lists the other mistakes.

```lua
local events = require('haylen.events')

local wallet = {coins = 0}
events.on('coinCollected', function(amount)
    wallet.coins = wallet.coins + amount
end)

-- The filter lets only large piles through, and the priority makes this listener run first.
events.on('coinCollected', function(amount)
    print('A pile of ' .. amount .. ' coins.')
end, {priority = 5, filter = function(amount) return amount >= 10 end})

events.on('coinCollected', function()
    print('The first coin of the run.')
end, {once = true})

local counter = events.on('coinCollected', function()
    print('One more pickup.')
end)

events.emit('coinCollected', 1)
events.emit('coinCollected', 25)
print(wallet.coins) -- 26

counter:disconnect()
```

### events.emit(name, ...)

Delivers the event `name` with the values after it to its listeners right away. It returns `true` when a listener consumed the event and `false` otherwise, also when nobody listens. An error raised by a listener reaches the caller.

```lua
local events = require('haylen.events')

-- The shield listens first and absorbs one hit while it is up.
local shield = {up = true}
events.on('hit', function(damage)
    if shield.up then
        shield.up = false
        return true
    end
end, {priority = 10})

local player = {health = 100}
events.on('hit', function(damage)
    player.health = player.health - damage
end)

print(events.emit('hit', 30)) -- true
print(events.emit('hit', 30)) -- false
print(player.health) -- 70
```

### events.emitTo(channel, name, ...)

Delivers the event like `events.emit`, on the channel `channel`. The listeners of that channel and the listeners without a channel hear it. It returns whether a listener consumed the event.

```lua
local events = require('haylen.events')

events.on('damage', function(amount) print('The player took ' .. amount .. '.') end, {channel = 'player'})
events.on('damage', function(amount) print('Someone took ' .. amount .. '.') end)

-- Both listeners hear the first event, and only the second one hears the other.
events.emitTo('player', 'damage', 5)
events.emitTo('enemy', 'damage', 8)
```

### events.post(name, ...)

Queues the event `name` with the values after it and delivers it at the end of the frame, after rendering. The values stay alive until then. The call returns nothing, because no listener has run yet.

```lua
local events = require('haylen.events')

events.on('levelSaved', function(slot)
    print('The level is saved in ' .. slot .. '.')
end)

events.post('levelSaved', 'slot1')
print('The save is queued.') -- Prints before the listener runs.
```

### events.postTo(channel, name, ...)

Queues the event like `events.post`, on the channel `channel`.

```lua
local events = require('haylen.events')

events.on('chat', function(text) print('Team: ' .. text) end, {channel = 'team'})

events.postTo('team', 'chat', 'Regroup at the campfire.')
```

### events.topics()

Returns a list with one table for each event name that has ever had a listener, sorted by name. Use it to find listeners that pile up or events that nobody hears. Each table has these fields.

| Field | Type | Meaning |
| --- | --- | --- |
| `name` | string | The name of the event. |
| `listeners` | integer | The listeners that are still subscribed. |
| `emissions` | integer | Every delivery of the event since its first listener subscribed, whether a listener heard it or not. |
| `stale` | integer | Listeners whose owner is already gone, such as an owner table that the garbage collector freed. The next delivery of the event or the end of the frame removes them. |

```lua
local events = require('haylen.events')

events.on('turnStarted', function() end)
events.emit('turnStarted')
events.emit('turnStarted')

for _, topic in ipairs(events.topics()) do
    print(topic.name .. ': ' .. topic.listeners .. ' listeners, ' .. topic.emissions .. ' deliveries, ' .. topic.stale .. ' stale.')
end
```

### Delivery

An event of the app has a name and carries any number of Lua values. Every listener receives those values as its arguments. An event of the engine or of a plugin carries one table, as [engine events](#engine-events) describes, and only the engine or the plugin publishes it.

- **Order.** Listeners with a higher priority run first. Listeners with the same priority run in the order they subscribed.
- **Consuming.** A listener that returns `true` consumes the event. The listeners after it skip the event, and `events.emit` returns `true`.
- **Now or at the end of the frame.** The function `events.emit` delivers the event at once, inside the call. The function `events.post` queues the event and delivers it at the end of the frame, after every scene has rendered. A queued event keeps its values until then. An event that a listener posts while the queued events run waits for the end of the next frame.
- **Channels.** A channel is a name that narrows who hears an event, such as `'player'`. The functions `events.emitTo` and `events.postTo` publish an event on a channel. A listener with the option `channel` hears only the events of that channel. A listener without a channel hears every event, on any channel or on none. The engine publishes its events on no channel, so only listeners without a channel hear them.
- **Changes during a delivery.** A listener may subscribe and unsubscribe listeners while an event is delivered. A listener that subscribes during a delivery first hears the next event. A listener that an earlier one unsubscribed is skipped.
- **Errors.** An error raised by a listener of `events.emit` reaches the code that called `events.emit`, and the remaining listeners skip the event. An error raised by a listener of a queued event or of an engine event stops the app and shows the error screen with the message and its stack trace.

### Owners

An owner is a table or a userdata, such as a scene, an autoload, a GUI or a game object, that ends a listener together with itself. Pass it as the option `owner`. The [subscription scopes](../core/lifecycle.md#subscription-scopes) of the lifecycle guide explain the idea. These are the API facts.

- A scene ends when it unloads, and a GUI ends when it closes.
- Any other owner ends when the garbage collector frees it. Its listeners then end at the end of that frame.
- The owner keeps the functions of its listeners, and the bus never keeps the owner. So a listener may use its owner freely without keeping it alive.
- Without the option `owner`, a listener belongs to the default owner. In development, a listener that a module adds while its top level runs belongs to that module, so a [reload](hot-reload.md) of the module ends it. Otherwise the listener belongs to the scripts of the app and lives until it disconnects or the app stops. As the app stops, it still hears `appStopping`, the end of the scenes and the stop of the autoloads, and nothing after them.
- An owner that is not a table or a userdata raises `An owner must be a table or a userdata, not <type>.`.

A scene hands itself over as the `owner`. Every engine function that registers a listener, a task or a job takes the same option, such as `signal:connect`, `timer.after`, `tween.to`, `jobs.spawn`, `haylen.spawn`, `socket:on` and `debug.addMonitor`.

```lua
local events = require('haylen.events')

local Guard = {}
Guard.__index = Guard

function Guard.new(name)
    local self = setmetatable({name = name, alert = false}, Guard)
    -- The listener ends with the guard and never keeps it alive.
    events.on('alarm', function() self.alert = true end, {owner = self})
    return self
end

local guard = Guard.new('North gate')
events.emit('alarm')
print(guard.name .. ' is alert: ' .. tostring(guard.alert) .. '.')

-- Once the collector frees the guard, its listener ends at the end of the frame.
guard = nil
collectgarbage()
```

### Engine events

The engine publishes these events on the bus. Each one is a C++ type of the [type registry](../core/types.md), and an event with fields passes them to its listeners as one table, with the values of enums by their names and without the fields that hold nothing, so a later version can add fields without breaking the listeners that exist. An event without fields passes nothing. A number reaches Lua as the value its C++ field holds, so a field of a float shows the float exactly, such as `0.10000000149011612` for `0.1`. A plugin of the app publishes its own events the same way, as [the bus from C++](../core/types.md#the-bus-from-c) shows. The plugins of the engine that act on a fact before the app hears it, such as the audio, run first, and those that act after it, such as the storage, run last. Every listener of an engine event hears it even when another one fails. Most events arrive at once, while the engine handles the change. The events marked as queued arrive at the end of the frame, like an event of `events.post`. The lifecycle guide explains [where each platform event comes from](../core/lifecycle.md#events-by-platform).

A scene that C++ code pushed arrives as `false` in the fields `scene`, `from` and `to`. A GUI that C++ code mounted leaves the field `gui` empty.

#### App and plugins

| Event | When | Value |
| --- | --- | --- |
| `appStarted` | After `source/main.lua` ran, before the first frame. | None. |
| `appActive` | The app came back to the foreground with the focus. | None. |
| `appInactive` | The app is still visible but does not have the focus. The window lost the focus, the system interrupted the app, such as with a phone call or another app that took the audio focus on Android, or native UI of a plugin covers the app, as [`haylen.appCovered()`](haylen.md#haylenappcovered) tells. | None. |
| `appBackground` | The app went to the background. Right after the listeners run, the engine makes the files of `haylen.storage` durable and saves the unsaved changes of `haylen.preferences`. | None. |
| `memoryReclaim` | The scripts free what nothing reaches anymore: after the scenes that left unloaded, before the next scene loads where they unload first, and before `appLowMemory`. | `{}` |
| `appLowMemory` | The platform is short of memory. The engine has already dropped the assets that nothing holds. | `{level}`, `'warning'` when the app frees what it can rebuild, or `'critical'` when the system is about to end apps, as the [lifecycle guide](../core/lifecycle.md#memory-quitting-and-device-changes) describes. |
| `appQuitRequested` | The player asked to close the window, or to quit the app through its menu, Command+Q or the Dock on macOS. | None. |
| `appStopping` | The app is about to stop, before the scenes leave and the autoloads stop. | None. |
| `fileOpened` | A file of a type that the `fileType` contributions of its plugins declare opened the app, such as a level that the person taps in the files of the system. The path names a file that the app reads, which some platforms copy for it into a folder that the system empties, so the app keeps what it needs in its storage. The file reaches the app when and as a link does, as `linkOpened` tells, and the [distribution guide](../tools/distribution.md#files-that-open-the-app) lists what each platform hands over. | `{path, name}` |
| `filesDragged` | The person drags files from the system over the window, or takes them out of it again. It arrives at the start of the next frame, once for the moves of a frame, and before the `filesDropped` that may end the drag. The point is where the files are, in design units, and `over` is `false` once they left the window or fell without a file that the app takes. Some systems tell only as something falls what it is, so a text that the person drags reports itself too. A node of a GUI shows that it takes files with [`filesEnter` and `filesLeave`](ui.md#files-from-the-system) instead. | `{x, y, over}` |
| `filesDropped` | The person dragged files from the system over the window and dropped them, which reach the app that plays together, at the start of the next frame. Each path names a file that the app reads, or a folder on the desktops. On the web it names a copy in the memory of the page, so the app removes the files that it no longer needs. On iOS, iPadOS, visionOS, Mac Catalyst and Android it names a copy in a folder that the system empties, so the app keeps what it needs in its storage. The point is where they fell, in design units, as `mousePosition` of [`haylen.input`](input.md). Files that fall on a node of a GUI with a handler of [`filesDrop`](ui.md#files-from-the-system) go to that node instead. The [lifecycle guide](../core/lifecycle.md#files-dropped-on-the-window) has an example. | `{files, x, y}`, where each entry of `files` is `{path, name}` |
| `linkOpened` | A link opened the app, such as one of a URL scheme that its plugins declare or a universal link. The link that launched the app arrives after `source/main.lua` ran, and a link that opens the app while it runs arrives at the start of the next frame. A link that arrives while an app that this app launched plays ends that app, and this app hears the link once it starts again, as [`haylen.launch`](haylen.md#haylenlaunchpath-options) describes. On the web, the page is the link that opened it, so the app hears the links that the page or the web module of a plugin hands over with `openLink`, as the [lifecycle guide](../core/lifecycle.md#events-by-platform) describes. | `{url}` |
| `backgroundTaskStarted` | A plugin started a task that the system runs the app for in the background, or the app started again while the task lasts. It arrives once the app started, so the listeners of `source/main.lua` or `source/background.lua` hear the task that started the app. Finish it with `event.task:finish()`, as the [lifecycle guide](../core/lifecycle.md#background-tasks) describes. | `{task, name, seconds}`, with the [`BackgroundTask`](haylen.md#backgroundtask) and the seconds that it has left. |
| `backgroundTaskEnded` | A background task ended: the app finished it, its seconds passed, the system took its time back or the plugin that started it ended. | `{task, name, reason}`, with the [`BackgroundTask`](haylen.md#backgroundtask), where `reason` is `'finished'`, `'failed'` or `'expired'`. |
| `appErrorRaised` | An error stopped the app and the error screen shows. Queued. | The report `{code, phase, message, file, line, traceback, frames}` of the error, with `callback` for an error of the execution budget, which the web page also receives in `onError`, as [errors and stack traces](../core/lua.md#errors-and-stack-traces) describes and the [error records](../tools/build.md#error-records) of the web explain field by field. |
| `appRecovered` | The app leaves the error screen, through the `Back to the app` button of a [recoverable](haylen.md#haylensetrecoverablerecoverable) app or `haylen.recover()`. It arrives at the start of the next frame, before the app updates again. | The report of the error, like `appErrorRaised`. |
| `paused`, `unpaused` | The function [`haylen.setPaused`](haylen.md#haylensetpausedpaused) changed the pause of the game. | None. |
| `pluginStarted`, `pluginStopped` | A plugin of the engine started or stopped, with its id. The built-in plugins start before any script runs. | `{id}` |
| `autoloadStarted`, `autoloadStopped` | An autoload started or stopped. | `{name}` |
| `resimulationChanged` | The function [`snapshots.setResimulating`](snapshots.md#snapshotssetresimulatingvalue) changed whether the steps that run now play again after a restore. | `{resimulating}` |

```lua
local events = require('haylen.events')
local storage = require('haylen.storage')

events.on('appBackground', function()
    storage.writeJson('data/autosave.json', {savedAt = os.time()})
end)

events.on('appErrorRaised', function(report)
    print('The app stopped at ' .. report.file .. ':' .. report.line .. '.')
end)
```

#### Scenes and transitions

The [scene lifecycle](../core/lifecycle.md#scene-lifecycle) explains the order of these events.

| Event | When | Value |
| --- | --- | --- |
| `sceneLoading`, `sceneLoaded` | A scene started loading, or its load finished. | `{scene}` |
| `sceneLoadFailed` | The load of a scene failed, right before the scene unloads. A listener that consumes it takes the failure of the change, as [`haylen.scene`](scene.md#errors) describes. | `{scene, error}`, where `error` is the message of the error. |
| `sceneEntered`, `sceneExited` | A scene entered or left the stack. | `{scene}` |
| `sceneUnloaded` | A scene unloaded: after it exited, after its load failed or when its preload was cancelled. | `{scene}` |
| `sceneCovered`, `sceneUncovered` | A pushed scene covered the scene, or the scene is on top again. | `{scene}` |
| `sceneExitTransitionStarted` | A change started to take the top scene off the screen. | `{scene}` |
| `sceneEnterTransitionFinished` | A change ended and its transition finished. It names the top scene after the change. | `{scene}` |
| `transitionOutStarted`, `transitionOutFinished` | The out half of a transition started to hide the current scenes, or finished. An effect that covers the screen finishes at full cover, and the next scene then loads. An effect that shows both scenes finishes at its exit point. | `{from, to}`, the top scene before the change and the scene that the change brings on top. |
| `transitionInStarted`, `transitionInFinished` | The in half of a transition started to show the scenes after the change, or finished, which ends the change. An effect that shows both scenes starts both halves together. | `{from, to}`, where `to` is the top scene after the change. |

The field `from` or `to` is absent when that side has no scene, such as `to` after the last scene left the stack, or `from` once the scene that left unloaded, since the engine lets go of it there.

```lua
local events = require('haylen.events')
local scene = require('haylen.scene')

events.on('sceneEntered', function(event)
    print('Entered the scene ' .. tostring(event.scene.name) .. '.')
end)

events.on('sceneLoadFailed', function(event)
    print('A scene failed to load: ' .. event.error)
end)

scene.push({name = 'title'})
```

#### 3D nodes

| Event | When | Value |
| --- | --- | --- |
| `originShifted` | The origin of a tree of 3D nodes moved, through [`tree:shiftOrigin`](nodes3d.md#treeshiftoriginoffset), `tree:followOrigin`, a plugin or a saved state that the tree went back to. The nodes, the bodies and the rest of the engine stand at their new positions already, so the listener moves the positions that the app keeps itself, as the [guide](../3d/world-cells.md#worlds-of-many-kilometers) lists. | `{tree, world, origin, offset, restored}`, where `tree` is the `key` of the tree, `world` the number of its world, `origin` the new origin and `offset` how far it moved, both a `DVec3`, and `restored` tells whether a saved state brought the origin back, whose other saved parts bring their own positions back. |

```lua
events.on('originShifted', function(event)
    if event.tree == self.tree.key then
        self.camera:shiftOrigin(event.offset)
        self.goal = event.offset:rebase(self.goal)
    end
end, {owner = self})
```

#### Window and screen

| Event | When | Value |
| --- | --- | --- |
| `windowAttached`, `windowDetached` | The app got a window while it ran, or lost it while a plugin holds the engine, as [`window.attached()`](window.md#windowattached) tells and [the engine without a window](../core/lifecycle.md#the-engine-without-a-window) explains. | None. |
| `windowResized` | The framebuffer changed size. A window without area, such as a canvas that its page hides, publishes nothing until it has an area again, while the app draws nothing and lays nothing out. | `{width, height}` in pixels. |
| `windowFocusGained`, `windowFocusLost` | The window gained or lost the keyboard focus. | None. |
| `windowFullscreenChanged` | The window entered or left fullscreen. | `{fullscreen}` |
| `windowOrientationChanged` | The screen turned between landscape and portrait, as [`window.orientation()`](window.md#windoworientation) reports it. Desktop windows always count as landscape. | `{orientation}`, `'landscape'` or `'portrait'`. |
| `windowSafeAreaChanged` | The safe area moved, such as after a rotation, or when a native view of a plugin reserved or released an edge of the screen. | `{x, y, width, height}` in design units, the same rectangle as [`viewport.safeRect()`](viewport.md#viewportsaferect). |
| `windowCutoutsChanged` | The cutouts of the screen over the window appeared, moved or went away, such as after a rotation, or a safe area simulation replaced them, as [`viewport.cutouts()`](viewport.md#viewportcutouts) reports them. | `{cutouts}`, the list of cutouts as `{x, y, width, height}` in design units, empty without one. |
| `windowFoldChanged` | The fold of a foldable or dual-screen device across the window appeared, moved, went away or changed its state, or a simulation replaced it, as [`window.fold()`](window.md#folds-and-dual-screens) reports it. | `{posture, segments, fold}`. The field `posture` is `'flat'`, `'tabletop'` or `'book'`. The list `segments` holds the areas of the window on each side of the fold as `{x, y, width, height}` in design units, or one area for the whole window without a fold. The field `fold` is absent without a fold, and otherwise holds `x`, `y`, `width` and `height` in design units, `axis`, `state`, `separating` and `occluding`. |
| `ambientChanged` | The ambient mode of the screen of a watch began, ended or changed, as [`window.ambient()`](window.md#windowambient) reports it. | `{active, lowBit, burnInProtection}`, the same table as `window.ambient()`. |
| `windowMoved` | The desktop window moved, because the player dragged it, the app placed it or the system moved it. A move publishes each new position once. | `{x, y}`, the top left corner of [`window.frame()`](window.md#desktop-windows) in desktop points. |
| `windowDisplayChanged` | The window moved to another display, as [`display.current()`](display.md#displaycurrent) reports it. | `{display}`, the id of the display. |
| `keyboardShown` | The on-screen keyboard appeared or changed its frame, such as when a suggestion bar shows. | `{x, y, width, height}`, the area it covers in design units, like `viewport.safeRect()`. |
| `keyboardHidden` | The on-screen keyboard went away. | None. |
| `screenAppeared`, `screenDisappeared` | A screen of the [navigation](../ui/navigation.md) of `haylen.ui` shows and its transition ended, or it no longer shows, right before its own hook of that name. | `{name, location}`, the `name` of the screen and the location that a router showed it for, each an empty text without one. |
| `guiMounted`, `guiUnmounted` | A GUI of [`haylen.ui`](ui.md) was mounted or unmounted. | `{gui}` |

```lua
local events = require('haylen.events')

events.on('windowSafeAreaChanged', function(safe)
    print('The HUD fits in ' .. safe.width .. ' by ' .. safe.height .. ' units.')
end)

events.on('keyboardShown', function(area)
    print('The keyboard covers ' .. area.height .. ' units at the bottom.')
end)
```

#### Devices and system

| Event | When | Value |
| --- | --- | --- |
| `displayConnected`, `displayDisconnected` | A display connected or disconnected, such as a monitor or an external display, or a browser showed the page another screen, as [`haylen.display`](display.md#events) describes. | `{display, name}`, the id and the name of the display. |
| `displayChanged` | A display changed its bounds, work area, pixel density, refresh rate, headroom, modes, name or appearance, such as when the taskbar moved. | `{display, name}` |
| `outputShown`, `outputResized` | An output of the app on another display showed, or its target changed its size, as [`haylen.display`](display.md#events) describes. | `{output, display, width, height, pixelDensity}` |
| `outputHidden` | The platform holds an output back. | `{output}` |
| `outputClosed` | An output closed. | `{output, display, ending, reason}` |
| `outputInput` | The pointer over the window of an output pressed, released, moved or scrolled. | `{output, type, x, y}` with the fields of its type. |
| `gamepadConnected`, `gamepadDisconnected` | A gamepad was plugged in or removed. The gamepads that are connected when the app starts are announced on its first frame. | `{gamepad, name}`, where `gamepad` counts from 1 like [`haylen.input`](input.md). |
| `userDeviceLost`, `userDeviceRegained` | The gamepad of a [user](input.md#users) was removed, or a gamepad was plugged in again at its index. | `{user, gamepad}`, where `user` is the `id` of the user and `gamepad` counts from 1. |
| `audioInterrupted`, `audioResumed` | The system took the audio, such as for a phone call, and every voice paused. Or the system gave the audio back while the app is active or plays in the background, and the voices resumed. The [audio reference](audio.md#events) explains both. | None. |
| `audioRouteChanged` | The audio output moved to another device, such as when headphones were unplugged. | None. |
| `audioSessionChanged` | The session that the requests of the app and its plugins combine into changed, as the [audio reference](audio.md#events) describes. | `{active, category, record, voice, mixWithOthers, yield}` |
| `audioUnlocked` | A browser let the audio play after the first interaction with the page. | None. |
| `audioBuffering` | A voice of a sound of the network waits for its bytes, or plays again, as [`audio.openSoundAsync`](audio.md#audioopensoundasyncaddress-options) describes. | `{voice, buffering}`, the voice and whether it waits. |
| `audioPlaybackFailed` | The file of a streamed voice could not be read to its end, so the voice ended early, as the [audio guide](../audio/audio.md#remote-sounds) describes. | `{voice, message}`, the voice and the reason. |
| `audioFocusChanged` | The audio focus of Android, which another app took, such as a player of music or a phone call, or which the app has again. Only Android sends it, for the audio of the engine and for a plugin that brings an audio of its own. An app listens to `audioInterrupted` and `audioResumed`, which tell of every interruption on every platform. | `focused`, `false` while another app has the focus. |
| `audioServicesReset` | The audio services of iOS, tvOS or Mac Catalyst restarted, and the engine opened the audio device again. | None. |
| `backRequested` | The question of the platform whether the app takes the next press of its back button: a listener that returns `true` takes the press, which then reaches the app as input instead of leaving it. Android and the Apple TV ask in every frame, also when nobody presses, and the other platforms never ask, so a listener only answers. The UI takes it first while a popup is open or the navigation can go back, as the [lifecycle guide](../core/lifecycle.md#the-back-button) describes. | None. |
| `systemThemeChanged` | The system switched between light and dark colors, as [`system.theme()`](system.md#systemtheme) reports them. | `{theme}`, `'light'` or `'dark'`. |
| `batteryChanged` | The level, the charging or the state of the battery changed, as [`system.battery()`](system.md#systembattery) reports it. | `{level, charging, state}`, without `level` when the platform does not know it. |
| `powerSavingChanged` | The power saving mode of the system turned on or off, as [`system.powerSaving()`](system.md#systempowersaving) reports it. | `{enabled}` |
| `thermalStateChanged` | The device runs hotter or cooler, as [`system.thermalState()`](system.md#systemthermalstate) reports it. | `{state}`, `'nominal'`, `'fair'`, `'serious'`, `'critical'` or `'unknown'`. |
| `timeZoneChanged` | The time zone of the device changed, as [`system.timeZone()`](system.md#systemtimezone) reports it. | `{timeZone}`, the IANA name of the zone. |
| `systemLanguagesChanged` | The languages that the person prefers on the device changed, as [`system.languages()`](system.md#systemlanguages) reports them. | `{languages}`, most preferred first, in their canonical form. |
| `languageChanged` | The current language of [`haylen.localization`](localization.md#events) changed, because the app picked one, the languages of the system changed or a language that the app added matches better. It comes at the start of the frame after the change, once however many changes the frame made. | `{language, previous}`, where `previous` is empty when no language was current before. |
| `accessibilitySettingsChanged` | The text size, reduced motion, high contrast, reduced transparency, forced colors, screen reader, double click interval, double tap interval or long press time of the system changed, as [`accessibility.settings()`](accessibility.md#accessibilitysettings) reports them. | `{textScale, reducedMotion, highContrast, reducedTransparency, screenReader, forcedColors, doubleClickInterval, doubleTapInterval, longPressDuration}` |
| `graphicsChanged` | Another graphics API or GPU took the place of a lost one, and the app starts again right after its listeners ran, as [`haylen.graphics`](graphics.md#events) describes. | `{api}`, the name of the graphics API that the app starts on. |
| `graphicsRestored` | Another GPU device replaced a lost one, and the engine brought back what it keeps, as [`haylen.graphics`](graphics.md#events) describes. | `{textures, renderTargets, buffers}`, lists of what came back empty. |
| `saveSlotWritten` | The function `storage.writeSlot()` or `storage.writeSlotAsync()` of [`haylen.storage`](storage.md) wrote a slot. A cloud save plugin uploads it. | `{slot, version}` |

```lua
local events = require('haylen.events')

events.on('gamepadConnected', function(info)
    print('Gamepad ' .. info.gamepad .. ' is a ' .. info.name .. '.')
end)

events.on('systemThemeChanged', function(change)
    print('The system now uses ' .. change.theme .. ' colors.')
end)
```

#### XR

The sessions of [`haylen.xr`](xr.md) publish `xrSessionStateChanged` and the events of the bounds, the hands, the body, the face, the planes, the meshes of the world and the anchors, whose names all start with `xr`. The [reference of XR](xr.md#events) lists each one with its data.

```lua
local events = require('haylen.events')

events.on('xrSessionStateChanged', function(session)
    print('The ' .. session.mode .. ' session is now ' .. session.state .. '.')
end)
```

#### Network

| Event | When | Value |
| --- | --- | --- |
| `networkOnline`, `networkOffline` | The device gained or lost its network. Browsers report it, Android reports it with the permission `android.permission.ACCESS_NETWORK_STATE`, and Apple platforms report it, macOS included. The first report publishes the state the app starts in, usually on its first frame. [`haylen.networkState()`](haylen.md#haylennetworkstate) returns the last state at any time. | None. |
| `webSocketConnected` | A WebSocket of [`haylen.net`](net.md) opened, the first time or after reconnecting. | `{url, protocol}` |
| `webSocketDisconnected` | An open WebSocket lost its connection or closed, before it reconnects or ends. | `{url, code, reason}` |
| `webSocketReconnecting` | A WebSocket with reconnection planned its next attempt after the connection dropped or an attempt failed. | `{url, attempt, delay}`, where `attempt` counts from 1 and `delay` is the wait in seconds. |

```lua
local events = require('haylen.events')

events.on('networkOffline', function()
    print('The device is offline.')
end)

events.on('webSocketReconnecting', function(socket)
    print(string.format('The socket to %s retries in %.1f seconds, attempt %d.', socket.url, socket.delay, socket.attempt))
end)
```

#### Assets, content and development

| Event | When | Value |
| --- | --- | --- |
| `assetLoaded` | An asset of [`haylen.assets`](assets.md) entered the cache. Queued. | `{type, path}` |
| `assetUnloaded` | The last holder of a cached asset let it go, such as the last preload group that held it. Queued. | `{type, path}` |
| `assetReloaded` | During hot reload, a changed file updated a live asset in place. Queued. | `{type, path}` |
| `assetChanged` | During hot reload, a changed file left behind a live asset of a type that cannot update in place. The object that the app holds is stale until it loads the file again. Queued. | `{type, path}` |
| `contentUpdateAvailable` | A check of [`haylen.content`](content.md#events) found an update of the content. | `{generation, downloadBytes}` |
| `contentUpdateReady` | An update of the content is installed and plays from the next start. | `{generation}` |
| `contentUpdateFailed` | A check or a download of an update failed. | `{code, message}` |
| `contentRecovered` | The app fell back to earlier content when it started, because downloaded content could not play. It arrives during `appStarted`, so the listeners of `source/main.lua` hear it. | `{manifest, reason}`, where `manifest` is the ID of the content that could not play. |
| `moduleReloaded` | During hot reload, a changed Lua module reloaded in place, once for each module of a save, as [`haylen.hotReload`](hot-reload.md) describes. Queued. | `{module, path}` |
| `packageChanged` | During hot reload, files of the package changed in place after the assets read from them reloaded, once for each save that the app applies without a restart, before its modules reload. | `{paths}`, the paths of the files in the package, such as `content/ui/theme.json`. |
| `breadcrumbAdded` | The function `debug.addBreadcrumb()` added a breadcrumb, which a crash reporting or analytics plugin forwards to its service. | `{message, data, time}`, where `time` counts the seconds since 1970. |
| `objectCreated`, `objectDestroyed` | While object events are on, a counted object was created or destroyed, as [`haylen.debug`](debug.md#object-counts-and-events) describes. Queued. | `{type, count}`, where `type` is a counter name such as `'haylen.Sprite2D'` or `'Texture'`. |

```lua
local events = require('haylen.events')

events.on('assetUnloaded', function(asset)
    print('Released the ' .. asset.type .. ' ' .. asset.path .. '.')
end)

events.on('moduleReloaded', function(change)
    print('Reloaded the module ' .. change.module .. '.')
end)
```

## Errors

| Message | Cause |
| --- | --- |
| `Unknown option "<key>".` | The options of `events.on` hold a key that it does not take. |
| `Option tables only accept string keys.` | The options of `events.on` hold a key that is not a string. |
| `The option "<key>" of "on" is invalid: <reason>.` | An option has a value of the wrong type, such as a `priority` that is not an integer, a `once` that is not a boolean or a `filter` that is not a function. |
| `An owner must be a table or a userdata, not <type>.` | The option `owner` is another type. |
| `The name "<name>" is not the name of an event. Name an event in camelCase with letters and digits, such as "scoreChanged".` | The name of an event starts with an uppercase letter or holds something other than letters and digits, such as `'player.died'`. |
| `The event "<name>" belongs to the engine or a plugin, so only they publish it. Emit an event of the app under a name of its own.` | The functions `events.emit`, `events.emitTo`, `events.post` or `events.postTo` named an event of the engine or of a plugin. |
| `bad argument #<n> to '<function>' (<type> expected, got <type>)` | An argument has the wrong type, such as a name or a channel that is not a string, a listener that is not a function, or options that are not a table. |
