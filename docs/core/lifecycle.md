# 🔄 Lifecycle

This guide explains what happens to an app from its start to its stop. It covers the order in which the engine calls scenes, autoloads and plugins, the states that the platform moves the app through, how the game pause and the process modes decide what runs, how autoloads live next to the scenes, and how listeners, timers and tweens end together with the thing that owns them. Read it once you have a first scene running, as the [Lua guide](lua.md#scenes) shows. The engine publishes each moment of this lifecycle as an event of [`haylen.events`](../lua-api/events.md), with the same names in C++ and Lua, and the [list of engine events](../lua-api/events.md#engine-events) gives their values.

## Start, frames and stop

The engine starts an app in a fixed order.

1. The plugins of the process start once, before the first app of the process, and run the launch phases of the [plugins guide](plugins.md#launch-phases). Then the runtime reads `haylen.json` and creates the window and the engine. Every plugin of the engine starts and installs its Lua modules, and each one publishes `pluginStarted`.
2. The autoloads that `haylen.json` lists load in order. Each one gets its `start` hook and publishes `autoloadStarted`.
3. The file `source/main.lua` runs. It usually adds listeners and pushes the first scene.
4. The engine publishes `appStarted`, and the first frame begins.

Then every frame runs the same stages. The [architecture guide](architecture.md#the-frame) lists them in full detail, and the [plugins guide](plugins.md#stages-of-the-frame) says how plugins hook them.

1. In `platform`, the engine gathers what happened since the last frame. It publishes the changes of the window and the events of the plugins of the process, and native replies of the platform bridge, the answers of the system and the links arrive.
2. In `input`, the input of the player that arrived since the last frame, such as keys and touches, reaches the listeners of [`input.on`](../lua-api/input.md#inputontype-fn-options) in the order it arrived, and a scene hears only what arrives while it takes input, as the [scene reference](../lua-api/scene.md#input) describes. The gamepads, the action map and the gestures update, and the engine publishes the gamepads that connected or disconnected.
3. In `preUpdate`, assets that finished decoding on the workers create their GPU resources and reach the app, within the upload budget of the frame, also in the background in an app that [plays there](../audio/audio.md#loading-while-the-app-is-away). Varn's event loop runs, so promises settle and the tasks of `async` and of scenes resume.
4. In `fixedUpdate`, fixed steps run for the time that passed, at most `maxFixedSteps` of them, as [fixed steps](#fixed-steps) explains. For each step, the top scene gets `fixedUpdate`, fixed-step tweens advance, and the autoloads get `fixedUpdate`.
5. In `update` and `lateUpdate`, the frame updates. Timers and tweens advance, and the autoloads get `update`. Then scene loads that finished or failed settle, the pending scene change moves through its phases, the loading view gets `update`, and the top scene gets `update`. Once everything updated, bodies and attachments to bones place their nodes, the top scene gets `lateUpdate` and then the autoloads get `lateUpdate`, so a camera follows what moved before anything draws.
6. In `render` and `ui`, the frame draws, unless nobody sees it, such as on a [dedicated server](../network/dedicated-server.md#what-the-server-is) that loaded:
    - The visible scenes get `render`, and then the loading view and the autoloads get `render`.
    - The visible scenes get `ui`, and then the loading view, the autoloads and the GUIs get `ui`. A GUI that a scene owns draws only while its scene shows.
    - During a scene transition, the scenes before and after the change each draw into an image of their own, with the GUIs they own. The loading view and the autoloads draw with the current scenes, and the transition effect draws the two images on the screen. The GUIs of no scene draw with the current scenes too, except during an effect that shows both scenes, such as a slide, where they draw on the screen above the effect, so a HUD of an autoload stays in place while the scenes move. The screens of an app move inside a scene, through the [navigation](../ui/navigation.md), and not through scene changes.
7. Events queued with `events.post` and deferred signal listeners run.

Every fact of the platform other than the input of the player, such as a change of the focus, reaches the listeners of the [event bus](../lua-api/events.md#engine-events) as it arrives. An app that redraws on change runs only the cheap stages of a frame that nothing changed in, as [redraw on change](architecture.md#redraw-on-change) describes.

When the app stops, the engine does these steps in order:

1. It publishes `appStopping`.
2. It removes every scene from the top down, together with a scene that is still loading and the preloaded scenes.
3. It stops the autoloads from the last to the first.
4. It stops the plugins in reverse order.

An app saves what it has to keep in these hooks, such as `exit` of a scene or `stop` of an autoload, and never in a `__gc` metamethod, since a finalizer that runs as the Lua state closes gets an error from every function that needs the engine.

A restart stops the app the same way, even in the middle of a load. Then it creates a new engine with a fresh Lua state that runs the whole start again. A hot reload of an edited `haylen.json` is such a restart. A hot reload of an edited Lua module runs none of this: the module reloads in place, and the modules that require it, the autoloads, the scenes of the stack and the objects of its classes hear the `reloaded` hook, as [`haylen.hotReload`](../lua-api/hot-reload.md) describes.

An app restarts in the state that the platform holds it in:

- An app that restarts while the platform keeps it in the background hears `appBackground` right after `appStarted`, and draws nothing until it comes back. That happens, for example, when a timer restarts it under the activity of a screen on Android.
- An app that restarts while its window lacks the focus starts `'inactive'` the same way. That happens, for example, for a hot reload saved from an editor in front of the window.

On Android the app also stops this way when its activity closes: through `haylen.quit()`, through the back button of the root screen, or when the player removes it from the recent apps. The activity then finishes normally.

```lua
local events = require('haylen.events')
local scene = require('haylen.scene')

for _, name in ipairs({'appStarted', 'sceneLoaded', 'sceneEntered', 'sceneEnterTransitionFinished', 'appStopping'}) do
    events.on(name, function() print('The event ' .. name .. ' fired.') end)
end

scene.push({
    enter = function(self) print('The scene entered.') end,
    update = function(self, dt)
        if not self.announced then
            self.announced = true
            print('The scene got its first update.')
        end
    end,
})
```

### Fixed steps

The fixed steps of the `fixedUpdate` stage run at `fixedRate` of `haylen.json`, 60 times per second by default, so physics and other simulations advance by the same time in every step. Each frame runs as many steps as the time that passed since the last frame holds, cut to `maxFrameTime`.

On most displays the frames end right on the edge of a step, such as one step in every frame at 60 refreshes per second or one in every other frame at 120, where a microsecond more or less in the time of a refresh would decide in which frame a step runs. The steps would then come as none and two in turns, and everything that `fixedUpdate` moves would stutter. So the clock keeps the pace that the frames have: within 3 percent of a step around the edge, half a millisecond at 60 steps per second, a step that ran on time goes on running a little early, and one that waited for the next frame goes on waiting. The steps never lead or trail the time by more than that, so an hour holds the same number of them. A display that refreshes at 59.94 or 75 hertz still shows a frame with two steps or none from time to time, because its frames and the steps truly drift apart, and the `interpolate` of [2D nodes](../2d/nodes.md#smooth-motion-of-the-fixed-step) and [3D nodes](../3d/nodes.md#smooth-motion-of-the-fixed-step) keeps the motion smooth even there.

When the steps cost more than the time they simulate, such as a pile of thousands of awake bodies on a slow phone, each frame owes more steps than the one before, and the frames would grow longer and longer. So a frame runs at most `maxFixedSteps` steps, 8 by default, and drops the time beyond them. The scaled time of the frame shrinks by the same amount, so `update`, timers and tweens slow down together with the simulation, and the whole game runs in slow motion until the steps keep up again. An app that asks for so few frames with `window.frameRate` that each one holds more steps than that, such as 5 frames per second, runs all of them. The steps keep their fixed length, so a simulation that steps the same way on every platform still does. The field `frame.droppedTime` of [`debug.stats()`](../lua-api/debug.md#debugstats) tells the milliseconds of game time that the current frame dropped.

```json
{
    "fixedRate": 60,
    "maxFixedSteps": 4
}
```

### The back button

The back button of the platform, the Back button of Android and the Menu button of the Apple TV remote, leaves the app at its root, as Apple and Google ask. An app that another app launched takes every press, so it leaves only through the return hold. The platform asks the engine whether the app takes the next press, through the question `backRequested` of the event bus. The UI takes it while a popup is open or the navigation can go back, the update screen of the content takes it while it shows, and an app whose [`window.setBackLeavesApp`](../lua-api/window.md#windowsetbackleavesappenabled) is `false` or whose recoverable error screen shows takes it too. A press that the app takes reaches it as input, as `uiCancel` and the escape of the platform. A listener of the app hears the question only when no part of the engine took the press, and returns `true` to take the press itself. A question asks an app that redraws on change for no frame, and a listener that fails shows the error screen, which takes the press.

The question comes far more often than the presses, so a listener only answers and changes nothing. It never tells that the person pressed the button: a press that the app takes comes as input.

| Platform | When the question comes |
| --- | --- |
| Android | After every frame, since the system has to know before the press whether back leaves the app, which its back animation shows. |
| Apple TV | In every frame, since a controller hands its buttons to the system or to the app before the press, and once more as Menu goes down. |
| The other platforms | Never, since none of them has a back button that leaves the app. |

No question comes before the first frame of the app, in an app that another app launched, or while `window.setBackLeavesApp` is `false` or a recoverable error screen shows, since the app takes every press then.

```lua
local events = require('haylen.events')

-- The map screen keeps the back button while its legend is open, and closes the legend at the press.
events.on('backRequested', function()
    return legendOpen
end)
```

### Launching another app

An app can launch another app package with [`haylen.launch(path, options)`](../lua-api/haylen.md#haylenlaunchpath-options), such as one that it downloaded. Once the frame ends, the app stops the way a restart does, and the launched package starts with a new engine. The launched app may stop through `haylen.quit()`, through the Close button of its error screen or through the return hold, a hold of Escape, of play and pause of a TV remote, of Menu and Options of a gamepad together, of three still fingers or of the back button of a TV remote, whose gestures the launcher picks and the launched app turns on or off in `input.returnHold` of its `haylen.json`, as [`haylen.launch`](../lua-api/haylen.md#haylenlaunchpath-options) lists. A launcher can pass its palette for the hold panel. Then the launcher starts again from its own package, as a new run of the whole start. The function [`haylen.launched()`](../lua-api/haylen.md#haylenlaunched) tells an app which way it started. A launched app plays in development when the app that launches it names a development server, such as the one that [`haylen app serve`](../reference/commands.md) runs for an app, and the launcher keeps its own development session for its return.

## The whole lifecycle

The engine names every moment of the system, of the app and of its screen with one vocabulary of events, on every platform that reports it. The [events by platform](#events-by-platform) say where each one comes from and where it never fires.

| Moment | What the app hears | What it reads |
| --- | --- | --- |
| The app comes to the foreground with the focus. | `appActive` | `haylen.appState()` is `'active'`. |
| The app stays visible but loses the focus or native UI covers it. | `appInactive` | `'inactive'`, and `haylen.appCovered()` for a cover. |
| The app goes to the background, which on phones, tablets, TVs and in browsers is the last moment before the system may suspend or end it without another word. | `appBackground` | `'background'`, and `haylen.halted()`. |
| The app stops, because it quit, the person closed it or the system ends the process while it runs. | `appQuitRequested` where the platform asks first, then `appStopping` | `haylen.quit()` ends it from the app. |
| The app starts again after the system ended it in the background. | `appStarted` | [`storage.resumeState()`](../lua-api/storage.md#resume-state) |
| Another app of the process launched it. | `appStarted` | [`haylen.launched()`](../lua-api/haylen.md#haylenlaunched) |
| A file of a type that its plugins declare opened the app. | `fileOpened` | The path of a copy that the app reads comes as `path`, with the name of the file as `name`. |
| The person drags files of the system over the window. | `filesDragged` | The point where they are comes as `x` and `y`, and `over` is `false` once they left. |
| The person drops files of the system on the window. | `filesDropped` | The files come as `files`, each with its `path` and its `name`, and the point where they fell as `x` and `y`. |
| A link opened the app, such as one of a URL scheme that its plugins declare. | `linkOpened` | The link comes as `url`. |
| The system is short of memory. | `appLowMemory` with `'warning'` or `'critical'` | [`assets`](../lua-api/assets.md) holds only what something holds. |
| The light or dark colors of the system change. | `systemThemeChanged` | [`system.theme()`](../lua-api/system.md#systemtheme) |
| The battery changes. | `batteryChanged` | [`system.battery()`](../lua-api/system.md#systembattery) |
| The power saving mode of the system turns on or off. | `powerSavingChanged` | [`system.powerSaving()`](../lua-api/system.md#systempowersaving) |
| The device runs hotter or cooler. | `thermalStateChanged` | [`system.thermalState()`](../lua-api/system.md#systemthermalstate) |
| The time zone changes. | `timeZoneChanged` | [`system.timeZone()`](../lua-api/system.md#systemtimezone) |
| The network comes or goes. | `networkOnline`, `networkOffline` | [`haylen.networkState()`](../lua-api/haylen.md#haylennetworkstate) |
| The accessibility settings change. | `accessibilitySettingsChanged` | [`accessibility.settings()`](../lua-api/accessibility.md#accessibilitysettings) |
| The system takes the audio and gives it back, or the output moves. | `audioInterrupted`, `audioResumed`, `audioRouteChanged` | [`audio.interrupted()`](../lua-api/audio.md#audiointerrupted), while the state of the app stays as it is. |
| Another Android app takes the audio focus or gives it back, which the audio of the engine follows. An app listens to `audioInterrupted` and `audioResumed` instead. | `audioFocusChanged` | `focused` comes with the event. |
| The audio services of the system restart and the engine opens the audio device again. | `audioServicesReset` | [`audio.restartOutput()`](../lua-api/audio.md#audiorestartoutput) |
| The window is minimized and restored, or a phone, a tablet, a TV or a browser hides the app and shows it again. | `appBackground` and `appActive` | `'background'` while it hides. A desktop window that hides without being minimized, such as with Command+H, only makes the app `'inactive'`. |
| The window changes size, orientation, fold, safe area or display. | `windowResized`, `windowOrientationChanged`, `windowFoldChanged`, `windowSafeAreaChanged`, `windowDisplayChanged` | [`haylen.window`](../lua-api/window.md) and [`haylen.viewport`](../lua-api/viewport.md) |
| A display connects, disconnects or changes. | `displayConnected`, `displayDisconnected`, `displayChanged` | [`haylen.display`](../lua-api/display.md) |
| The on-screen keyboard shows or hides. | `keyboardShown`, `keyboardHidden` | The frame of the keyboard comes with `keyboardShown`. |

The language that the person picks in the settings belongs to [`haylen.localization`](../lua-api/localization.md). Links that open the app reach it as `linkOpened`, which the [routes of the navigation](../ui/navigation.md#routes-for-links) turn into the screen they name, and the native parts of the plugins that declare them also receive them, as the [plugin guide](../platform/plugins.md#links-and-notifications) describes, together with the taps of notifications. Some apps keep playing their sound in the background, such as a music player, which the [audio guide](../audio/audio.md#playing-in-the-background) describes with what each platform allows.

## App states

The platform moves the app between three states. The function `haylen.appState()` returns the current one, and each change publishes an event.

| State | Meaning | Event |
| --- | --- | --- |
| `'active'` | In the foreground with the focus. | `appActive` |
| `'inactive'` | Still visible, but the window lost the focus, such as to the screen of a phone call, or native UI of a plugin covers it. A window in the background also leaves the app inactive while a [display of a plugin](../platform/displays.md#displays-from-plugins) shows it, such as the car display of CarPlay while the phone is locked, so the app keeps drawing there. | `appInactive` |
| `'background'` | Hidden, such as a minimized window, another app on a phone or a hidden browser tab. | `appBackground` |

Each platform tells the engine about these changes in its own way.

- **iOS, iPadOS, tvOS and Mac Catalyst.** The scene of the app tells the engine. A scene that resigns active makes the app `'inactive'`, such as under the app switcher, Control Center, the Notification Center, a phone call or Siri, or behind another app in front of a Mac Catalyst window. A scene in the background makes it `'background'`, and a scene that becomes active again makes it `'active'`.
- **The web.** The page tells the engine. The window of the page losing the focus makes the app `'inactive'`. The focus moving between the canvas and other elements of the page, such as the buttons of a plugin dialog, changes nothing. A hidden tab (`visibilitychange`) sends the app to `'background'`, and a visible one brings it back. A page that goes away (`pagehide`), or that the browser freezes in the background (`freeze`, which Chromium sends before it may discard the page), starts saving the files of [`haylen.storage`](../lua-api/storage.md) once more. IndexedDB finishes that save when the browser lets it, since a page cannot hold its unload back. So the `appBackground` of the hidden tab before is what makes the files durable.
- **Android.** The window of the activity losing the focus to a dialog, a message or the notification shade makes the app `'inactive'`. That also holds when the app comes back from the background while such UI still has the focus. An Android app whose [audio session](../audio/audio.md#the-audio-session) does not mix with other apps also holds the audio focus while it is in the foreground. Another app that takes the audio focus, for a phone call or an alarm, takes the sound alone. The state of the app follows its window, so a game whose window has the focus plays on without sound. An app that comes to the foreground during a call has no sound until the system grants it the focus. A lasting loss, such as music that the player starts in another app from the notification shade, keeps the sound away until the app comes back to the foreground or [asks for the sound](../audio/audio.md#asking-for-the-sound), such as at the play of the lock screen.

The [events by platform](#events-by-platform) list where every event comes from.

### What the engine does on each change

The engine takes care of what every app needs when the state changes.

- **Leaving `'active'`** releases every held key, mouse button and touch, and every virtual button and stick of the on-screen controls. So nothing stays pressed when the player comes back. The window losing the focus releases them too, also in an app that something else made `'inactive'` before, since their releases go to the window that takes the focus.
- **Going to `'background'`** stops rendering, and it suspends the audio device and holds the loads of [`assets.loadAsync`](../lua-api/assets.md#assetsloadasyncpath-type-options) back until the app returns, unless the app [plays in the background](../audio/audio.md#playing-in-the-background). Once the listeners of `appBackground` have run, preferences with unsaved changes are saved and the files of [`haylen.storage`](../lua-api/storage.md) become durable, including what those listeners changed, on the I/O pool behind what the app queued there, while the platforms that suspend apps in the background give the app the time to finish through `haylen.platform.BackgroundHolds`. That matters because the platform may end an app in the background without warning. An app saves its own progress in a listener of `appBackground`. The [resume state](../lua-api/storage.md#resume-state) that it keeps with `storage.setResumeState` reaches the disk at the same moment, so a launch after the system ended the app finds where the player was. An app that keeps updating there, with `halt` set to `'never'`, still [runs its simulations and compute programs on the GPU](../graphics/shaders.md#work-in-updates-that-draw-nothing) on desktops and in browsers. On iOS, iPadOS, tvOS, visionOS, Mac Catalyst and Android that work waits until the app comes back, in a queue with a bound, so such an app stops it at `appBackground` and goes on at `appActive`.
- **Coming back from `'background'`** resumes the audio. The first frame after a halt takes no time, so timers, tweens and physics do not jump by the time the app was away.
- **An interruption of the audio by the system**, such as a phone call, an alarm, Siri or another Android app that takes the audio focus, pauses every voice and publishes `audioInterrupted`, while the app [plays on without sound](../audio/audio.md#playing-on-without-sound). Its end resumes them and publishes `audioResumed`, at once in an app that plays in the background and otherwise once the app is active. An app whose person presses play before that end asks for the sound with [`audio.endInterruptionAsync`](../lua-api/audio.md#audioendinterruptionasyncoptions). A change of the audio output publishes `audioRouteChanged`, as the [audio guide](../audio/audio.md#sessions-and-interruptions) explains.

### Halting the app

The lifecycle options decide whether the app keeps running while it is not active. The `lifecycle` section of `haylen.json` sets them, and `haylen.setLifecycle` changes them while the app runs. A halted app lets no time pass: scenes, autoloads, timers, tweens and fixed steps stand still, and input is held back. Varn's event loop still delivers network replies and the results of `async` tasks. The function `haylen.halted()` tells whether the app is halted right now.

| Option | Default | Meaning |
| --- | --- | --- |
| `halt` | `'background'` | The first app state that halts the app: `'never'`, `'background'` or `'inactive'`. Every state after it halts the app too, so `'inactive'` halts it while it is inactive and in the background. Haylen Island takes `'inactive'`, so the run stands still whenever the window loses the focus. It also opens its pause menu on `appInactive` and `appBackground`, so the run stays paused when the player comes back. |
| `muteOnFocusLoss` | `false` | Mutes the output while the app is not active. The mute applies after every bus, so the mutes of the buses stay what the app and the player chose, and the app reads and saves them unchanged. |

```json
{
    "name": "Haylen Island",
    "identifier": "com.haylen.app.island",
    "lifecycle": {"halt": "inactive", "muteOnFocusLoss": true}
}
```

```lua
local events = require('haylen.events')
local haylen = require('haylen')
local storage = require('haylen.storage')

local progress = {day = 3, wood = 12}

events.on('appBackground', function()
    storage.writeJson('data/progress.json', progress)
end)

events.on('appActive', function()
    print('Welcome back. The app is ' .. haylen.appState() .. '.')
end)

-- A music player keeps playing when the window loses the focus, and a strategy game may keep simulating in the background.
haylen.setLifecycle({muteOnFocusLoss = false})
print(haylen.lifecycle().halt, haylen.halted())
```

### Keeping the screen on

The system dims, locks or covers an app that gets no input for a while: the screen saver of a desktop or an Apple TV, the lock of an iPhone or an iPad and the screen timeout of Android. On iOS and tvOS the app then turns `'inactive'` or goes to the background, so a game that players drive with a controller would stop in the middle of a level, since the system counts no controller input as activity. An app that plays without touches or keys keeps the screen on with `"keepScreenOn": true` in the `window` section of `haylen.json`, or turns it on and off with [`window.setKeepScreenOnAsync`](../lua-api/window.md#windowsetkeepscreenonasyncenabled-options), such as only during a level or a cutscene. Menus and pause screens can leave the screen to the system, so the device still sleeps when the player walks away.

```lua
local events = require('haylen.events')
local window = require('haylen.window')

events.on('levelStarted', function() window.setKeepScreenOnAsync(true) end)
events.on('levelEnded', function() window.setKeepScreenOnAsync(false) end)
```

### Frames while the app is away

The event loop and the platform bridge run inside the frames of the app. So nothing arrives while the platform runs no frames at all. Each platform runs frames differently while the app is away.

- **Android.** A dialog, a message or the notification shade only takes the focus of the window, and the frames keep running under it. The activity pauses in the background and under every activity over the app, such as a document picker, a permission prompt or a screen that is an activity of its own. The app is then in the background and draws nothing, but it keeps ticking ten times a second, for as long as the process lives. Each tick is a frame of the app in the background. So Varn's event loop runs, Varn timers fire, cancellations and timeouts of bridge calls take effect, and network callbacks, `async` results and the replies and events of the platform bridge arrive while the other activity shows. An app whose `halt` is `'never'` also updates at that rate.
- **iOS, iPadOS, tvOS and Mac Catalyst.** The frames go on while the scene is inactive, such as under the app switcher or Control Center, and they stop while it is in the background, except in an app that [plays in the background](../audio/audio.md#playing-in-the-background), whose frames go on ten times a second while its sound plays.
- **The web.** Browsers stop the frames of a hidden tab.

Where the frames stop, these things wait and arrive in the first frame after the app comes back: the replies and events of the platform bridge, the ends of screens, Varn timers, network callbacks and `async` results.

Android also freezes the processes of cached apps. Freezing stops every thread of the app until it comes back, its ticks, the transfers of the network and the threads of native plugins included, so a connection may time out meanwhile. An app that the person left, such as with Home, stays the previous app for about a minute. Then it becomes cached, and Android freezes it some seconds later.

While a hold of `haylen.platform.BackgroundHolds` lasts, such as while the storage writes what the app changed as it went to the background, the engine keeps the process running. Android 13 and later may give a process in the background limited or no time to run, as the [process lifecycle](https://developer.android.com/guide/components/activities/process-lifecycle) of Android says, and Android 14 and later freeze a cached app about ten seconds after it becomes cached, as the [freezer of cached apps](https://source.android.com/docs/core/perf/cached-apps-freezer) describes. So from Android 12 on, the engine runs an expedited job of its own, the `JobService` that the `haylen` library declares, while any hold lasts. Android gives such a job at least a minute. When Android stops the job first, every hold that still lasts hears its expiry, and when Android refuses the job, because the app used up the quota of its expedited jobs, the hold fails with `failed`. Android 8.1 to 11 have no expedited jobs, so there a hold keeps the process running only as long as Android lets it.

The [screens](../lua-api/bridge.md#screens) of plugins follow the same rules on Android:

- A screen that is an activity of the app itself, such as the confirm screen of the demo plugin of the test project, keeps the process in the foreground, which Android never freezes.
- A screen of another app that the app started, such as the document picker, a browser page or a purchase flow, makes the app the previous app, which freezes about a minute later. Until then the app keeps ticking under the screen, and the answers of its threads and of the network reach it as they come.
- The answer of the screen itself always arrives, since Android wakes the process to deliver it.

### Memory, quitting and device changes

The engine publishes other moments of the app and the device as events too.

- **Low memory.** A warning of the system publishes `appLowMemory` with its `level`, after the Lua state collected what no script reaches anymore and the engine dropped every asset that nothing holds, the [streamed textures and meshes](../graphics/rendering.md#streaming) give back at least half of their memory, the UI let go of the [pictures](../ui/ui.md#pictures) that no screen shows and the renderers let go of the pipelines that nothing drew with for a minute or two. That is the moment to unload preload groups and caches that the app can rebuild. The level `'warning'` asks the app to free what it can, and `'critical'` says that the system is about to end apps, so the app also saves its progress. A platform that tells no level, such as iOS, sends `'warning'`.
- **Quit requests.** A request to close the window publishes `appQuitRequested`. It also comes from Quit in the menu of a Mac app, Command+Q and the Dock, as the [desktop guide](../platform/desktop.md#menus-and-quitting) describes. The app then stops through its lifecycle and its process ends, however the person closed it. The function `haylen.quit()` ends the app.
- **The on-screen keyboard.** The events `keyboardShown` and `keyboardHidden` follow it. The UI already avoids it by lifting the focused text field above it, as the [text input guide](../ui/text-input.md) explains.
- **The network.** The events `networkOnline` and `networkOffline` follow the network on every platform: browsers, Android, Apple platforms, Windows and Linux. The first report publishes the state that the app starts in, usually on its first frame, and later reports publish each change. The function `haylen.networkState()` returns the last state at any time.
- **Theme, battery, power saving, heat and time zone.** The events `systemThemeChanged`, `batteryChanged`, `powerSavingChanged`, `thermalStateChanged` and `timeZoneChanged` follow the light or dark colors of the system, the battery, the power saving mode of the system, such as the low power mode of an iPhone, how hot the device runs and the time zone of the device, once per change, as [`haylen.system`](../lua-api/system.md#events) describes. An app that sees power saving turn on or the device run hot does less work, such as fewer particles or a lower frame rate, and the local times of [`haylen.localization`](../lua-api/localization.md) follow a new time zone from the event on.
- **Accessibility.** The event `accessibilitySettingsChanged` follows the text size, reduced motion, contrast, transparency, forced colors and screen reader of the system, as [`haylen.accessibility`](../lua-api/accessibility.md#events) describes.
- **Orientation and folds.** The event `windowOrientationChanged` follows the screen, whose orientation `window.orientation()` reads and `window.lockOrientationAsync` locks, as [`haylen.window`](../lua-api/window.md) describes. The event `windowFoldChanged` follows the fold of foldable and dual-screen devices, its posture and the segments of the window on each side of it, as [folds and dual screens](../lua-api/window.md#folds-and-dual-screens) describes.
- **The safe area.** The event `windowSafeAreaChanged` follows the safe area of [`haylen.viewport`](../lua-api/viewport.md#viewportsaferect). It is the safe area of the device, widened edge by edge by the edges that native views of plugins reserve, such as a banner at the bottom. So UI anchored to the safe area moves out of their way on its own. Plugins read the same safe area in framebuffer pixels through the service `haylen.platform.SafeArea`, whose event `safeAreaChanged` scripts hear too, with the insets `left`, `top`, `right` and `bottom` in framebuffer pixels.
- **Desktop windows.** On desktops, `windowMoved` follows the position of the window, as the [desktop guide](../platform/desktop.md) describes.
- **Displays.** The events `displayConnected`, `displayDisconnected` and `displayChanged` follow the displays of the device, such as a monitor or an external display that connects, and `windowDisplayChanged` follows the display that shows the window, as [`haylen.display`](../lua-api/display.md#events) describes.

```lua
local events = require('haylen.events')

events.on('networkOffline', function()
    print('The game plays offline until the network comes back.')
end)

events.on('keyboardShown', function(frame)
    print('The keyboard covers the screen from y = ' .. frame.y .. '.')
end)
```

### Files dropped on the window

A person who drags files from the system and drops them on the window of the app expects the app to take them. The event `filesDropped` brings the files of one drop together, with the point where they fell, so a level editor opens the level and a photo app places each picture under the pointer:

```lua
local events = require('haylen.events')
local fs = require('fs')
local haylen = require('haylen')

events.on('filesDropped', function(drop)
    haylen.spawn(function()
        for _, file in ipairs(drop.files) do
            local text, reason = fs.readFile(file.path):await()
            print(file.name, text or reason, drop.x, drop.y)
        end
    end, {owner = self})
end, {owner = self})
```

A part of the interface takes files by itself: a node with a handler of [`filesDrop`](../lua-api/ui.md#files-from-the-system) takes those that fall on it, which then never reach `filesDropped`. While the person still drags, `filesDragged` tells where the files are, so an app marks the place that takes them.

An app that does not listen to the event changes nothing, and a page keeps running, because the engine never lets the browser open the dropped file. Only the window of the app takes files, not the window of an output. The app receives files of every type, so check what a file is before you use it. In C++ the event is `core::Engine::FilesDropped`, and the runtime of a port hands a drop over with `receiveFileDrop` of `haylen.platform.SystemState`, after it told of the drag with `moveFileDrag` and `leaveFileDrag`. An element of the page of a site or of a plugin that takes a drop for itself keeps it, once it calls `preventDefault` on the events `dragover` and `drop` of the browser. The test `PLT-018` of the test project shows the files with their size and their point.

### Covered by native UI

Plugins show native UI over the app, such as a full screen ad, a consent form, a sign-in sheet or a purchase dialog. While it shows, they tell the engine that it covers the app. Covered content must never play under native UI. So while any cover lasts, the app is `'inactive'` and halted, and its output is muted. That holds whatever the lifecycle options say and whatever the app unmutes meanwhile, and `haylen.appCovered()` returns `true`.

Covers nest. When the last one ends, the app returns to the state it would have without them: `'active'` when its window has the focus and nothing else interrupts it, with the mute that the player chose and without a jump of the clock. An app that goes to the background while covered goes there as usual. It comes back `'inactive'` while the cover lasts, and it stays in the background when the cover ends there.

The engine takes the cover at the start of every frame and publishes the state changes as usual. So an app pauses its game on `appInactive` the same way for a cover as for a phone call. A halted app would draw the same frame again and again. Instead, the engine draws one frame once the cover begins, which shows what the app drew for `appInactive`, such as a pause menu, and keeps it on the screen. It draws the frame again only when the window changes size or the app comes back from the background, since the frame on the screen no longer fits then. It draws every frame again once the cover ends.

The cover belongs to the platform, so an app that restarts under native UI, such as after a hot reload, becomes covered on its first frame. The [plugin guide](../platform/plugins.md#engine-services) shows how native code covers the app.

The [screens](../lua-api/bridge.md#screens) of plugins, such as a paywall or a sign-in page, cover the app the same way:

- The engine covers the app at the start of the frame after it asked for a screen, and only then hands the screen to the platform. So the app is `'inactive'`, halted and muted before the screen shows, and the cover ends when the screen ends.
- A screen that the app asks for while it is `'inactive'` in the foreground, such as right in the answer of a dialog before its window has the focus again, waits until the app is `'active'`. Then it covers the app the same way.
- While an opaque screen shows, the engine draws nothing at all, and the last frame stays on the screen. Only a [capture of the screen](../graphics/rendering.md#reading-pixels-back) that the app asks for draws one frame of the halted app, so its answer never waits for the screen to close.
- The screen belongs to the process as well. An app that restarts under it, such as after `haylen.requestRestart()`, starts covered. The end of the screen reaches it as the retained event `screenRestored` of the plugin, with the state that the earlier app gave.
- The same event carries the end of a screen whose process ended while it showed. Examples are a web page that left for a redirect and loaded again, and an Android app that the system ended in the background, as the [plugin guide](../platform/plugins.md#plugin-screens) describes.

```lua
local events = require('haylen.events')
local haylen = require('haylen')

events.on('appInactive', function()
    if haylen.appCovered() then
        print('An ad covers the game, which stands still until it closes.')
    end
end)

events.on('appActive', function()
    print('Back in the game.')
end)
```

### Sessions of XR

A [session of XR](../xr/xr.md) shows next to the window of the app and has a life of its own. The app state tells about the window, and the [state of the session](../xr/xr.md#states) tells what the person in the headset sees. So an app that runs in a headset listens to both.

| What happens | What the app hears |
| --- | --- |
| The person opens a menu of the headset over the session. | The event `xrSessionStateChanged` with the state `visible`, since the frames still show and the input goes to the menu. |
| The person takes the headset off, or the system hides the session. | The state `running`, since nobody sees the frames. |
| The system or the app ends the session. | The states `stopping` and `ended`. The window of the app stays. |
| The scene or another owner of the session ends. | The state `ended`, since a session ends with its owner. |

The lifecycle options follow the app state alone. An app with `"halt": "inactive"` stands still once its window loses the focus, and the person in the headset then sees a world that stopped, so such an app sets `halt` to `'background'` while its session is open. A game pauses by the state of the session:

```lua
local events = require('haylen.events')
local haylen = require('haylen')

events.on('xrSessionStateChanged', function(changed)
    if changed.state == 'visible' or changed.state == 'running' then
        haylen.setPaused(true)
    elseif changed.state == 'focused' then
        haylen.setPaused(false)
    end
end)
```

## The engine without a window

An app usually runs because its window shows. Some plugins need the app while no window of it exists, such as the car display of CarPlay, a media service that a car connects to or a message from a watch. Such a plugin holds the engine. A hold keeps the engine of the process running, and starts it when nothing started it yet, until the owner of the hold ends.

- **The start.** An engine that a hold starts runs `source/main.lua`, its autoloads, its frames, its timers and its sound as any app does. The function [`haylen.launchReason()`](../lua-api/haylen.md#haylenlaunchreason) returns the reason that the plugin gave, such as `'car'`, and `'window'` for an engine that its window started. A window that comes later leaves the reason as it was.
- **The window that comes and goes.** A window that opens while the engine runs attaches to that engine, so the app keeps its state and its sound, and publishes `windowAttached`. A window that closes while a hold lasts leaves the engine running and publishes `windowDetached`. The function [`window.attached()`](../lua-api/window.md#windowattached) tells which holds now. Once the window is gone and no hold lasts, the app stops as it does when its window closes.
- **Drawing.** Without a window the engine draws nothing to the screen of the app. It still draws the [outputs](../platform/displays.md#content-on-another-display) of other displays, such as the [display of a plugin](../platform/displays.md#displays-from-plugins) of the car, and lays its GUIs out at the size of its design, so they are ready when a window attaches. A frame that draws what the frame before it drew allocates nothing there either.
- **The app state.** An app without a window is in the `'background'`, and `'inactive'` while a display of a plugin shows it, so its lifecycle options and its [sound in the background](../audio/audio.md#playing-in-the-background) apply as for a hidden window.
- **The system.** A hold keeps the engine, never the process. The system still ends a process whenever its rules say, so the plugin keeps the process alive the way its platform offers, such as a service that a car binds to.

A plugin holds the engine through the function `holdEngine` of the service `haylen.core.Process` of the [plugin contract](../reference/contract.md), with the reason and an owner of `haylen.core.Lifetimes`, whose end lets the hold go. A plugin of C++ calls `hold` of the `core::EngineHolds` that `core::Kernel::getEngineHolds` returns, with the reason and a `core::Lifetime`.

On Android, the engine belongs to the process, not to an activity. The native part of a plugin calls `holdEngine(reason)` of its `HaylenPluginContext`, as [the Android context](../platform/plugins.md#the-android-context) describes, such as from a service that a car binds to. The hold loads the native library of the app when no activity did and starts the app without an activity. A `HaylenActivity` that opens joins the engine that runs, and one that Android destroys while a hold lasts, or only to make it again at once, such as for a new palette of the system, leaves it running with its sound, so the app keeps its state and publishes `windowDetached` and then `windowAttached`. The new activity takes what the app asked of the window from the one before it, the status bar, the navigation bar, the system gestures, the screen that stays on and whether the app takes back, and the tree of elements of the screen readers. Without an activity the frames run at the pace of an app in the background, and at the refreshes of the screen while a display of a plugin shows the app. The engine follows the displays, the theme, the languages, the battery, the power saving, the thermal status and the time zone from the moment the process loads the library, so an app without an activity reads them as an app with one does.

On iOS, iPadOS, tvOS, visionOS and Mac Catalyst, the app starts at the first scene of any role that holds the engine. The native part of a plugin calls `holdEngine:` of its `HaylenPluginContext` in a scene of its own, such as the scene of the car display of CarPlay, as [scenes of plugins](../platform/plugins.md#scenes-of-plugins) describes. A hold that comes before the scene of the window connected starts the app without a window, and the scene of the window that connects later takes the window over with the app as it runs. While the app has no window, its frames run at the refreshes of the screen of a display of a plugin that shows it, such as the car display, or from the timer of an app that plays audio in the background, as an app in the background does. A scene of the window that disconnects, such as the window that the person closes on an iPad, leaves the app running without a window, and on Mac Catalyst the app quits then unless a hold keeps it. The system ends the process whenever its rules say, so the app never ends by itself there once no hold and no window lasts.

```lua
local events = require('haylen.events')
local haylen = require('haylen')
local window = require('haylen.window')

print('The app started for "' .. haylen.launchReason() .. '", with a window: ' .. tostring(window.attached()) .. '.')

events.on('windowDetached', function()
    print('The window closed, and the car still shows the app.')
end)
```

## Background tasks

A system can wake an app in the background to do a short piece of work, such as a refresh that `BGTaskScheduler` of iOS, iPadOS, tvOS, visionOS and Mac Catalyst scheduled, or a work of WorkManager on Android. The plugin that scheduled the work owns its permission, its background mode and its schedule, and starts a background task of the engine once the system wakes the app for it, with the name that the system knows it by and the seconds that the system gives it. The engine itself declares and schedules nothing, so an app without such a plugin has no background tasks.

- **The engine.** A task holds the engine for the reason `'backgroundTask'` until it ends, so it starts an engine without a window when none runs, as [the engine without a window](#the-engine-without-a-window) describes. A hold of any other reason, such as the car display, names the reason of the engine before the tasks do.
- **The script.** An engine that a task started runs `source/background.lua` instead of `source/main.lua` and the autoloads, where the app has that file, so the work of the task runs without loading the app that people see. Once the app comes to the foreground, such as when its window opens, the engine starts again as the app with `source/main.lua`. An app without `source/background.lua` runs `source/main.lua` and reads [`haylen.launchReason()`](../lua-api/haylen.md#haylenlaunchreason) to tell.
- **The events.** The app hears `backgroundTaskStarted` with the `task`, its `name` and the `seconds` that it has left, also in an app that runs already, and every app that starts again while a task lasts hears it once more. It hears `backgroundTaskEnded` with the `task`, its `name` and the `reason`, `'finished'`, `'failed'` or `'expired'`. The function [`haylen.backgroundTasks()`](../lua-api/haylen.md#haylenbackgroundtasks) lists the tasks that run.
- **The finish.** The app calls [`task:finish({succeeded})`](../lua-api/haylen.md#backgroundtask) once its work is done, which tells the system through the plugin whether it succeeded. A task whose seconds pass ends as a failure in the next frame, with the reason in the log, before the system would stop the app. A task whose time the system takes back first ends as `'expired'`, which the log also tells.
- **The frames.** On iOS, iPadOS, tvOS and visionOS the frames of an app in the background run from a timer while a task lasts, and on Android the frames of an engine without an activity run anyway, so the event loop, the timers and the network go on until the app finishes.
- **The platforms.** macOS, Windows, Linux and the web have no background tasks that wake an app, since their apps keep running while they are open, so no task ever starts there and `haylen.backgroundTasks()` stays empty. A plugin answers `unsupported` with the reason for its own calls on those platforms.

A plugin starts a task through the registry `haylen.core.BackgroundTasks` of the [plugin contract](../reference/contract.md), with an object of `haylen.core.BackgroundTask` whose `finish` tells the system how the app finished it, and removes the task when the system takes its time back. A plugin of C++ calls `start` of the `core::BackgroundTasks` that `core::Kernel::getBackgroundTasks` returns. The native part of a plugin calls `startBackgroundTask` of its `HaylenPluginContext` on [Apple platforms](../platform/plugins.md#the-apple-context) and on [Android](../platform/plugins.md#the-android-context).

```lua
-- source/background.lua
local events = require('haylen.events')
local haylen = require('haylen')
local preferences = require('haylen.preferences')
local http = require('http')

local Background = {}

function Background.refresh(event)
    haylen.spawn(function()
        local response = http.client.get('https://api.example.com/news', {timeoutSeconds = event.seconds - 2}):await()
        local succeeded = response ~= nil and response.ok
        if succeeded then
            preferences.set('news', response.body)
        end
        event.task:finish({succeeded = succeeded})
    end)
end

events.on('backgroundTaskStarted', Background.refresh)

return Background
```

## Events by platform

Every event of the engine reaches the app on every platform where its source exists. The tables below say where each event of the platform comes from, where it never fires, and why. Native UI of plugins makes the app `'inactive'` on every platform while it [covers the app](#covered-by-native-ui). The test `PLT-006` of the test project lists these events for the platform it runs on and marks each one as it fires.

Some sources reach every platform beside what each table lists. The safe area that `debug.safeArea` of `haylen.json` or [`viewport.setSafeAreaSimulation`](../lua-api/viewport.md#viewportsetsafeareasimulationvalue) simulates publishes `windowSafeAreaChanged` and `windowCutoutsChanged`, and the fold that `debug.fold` or [`window.setFoldSimulation`](../lua-api/window.md#windowsetfoldsimulationvalue) simulates publishes `windowFoldChanged`, also where a table says that the device reports none. The safe area is in design units, so a new size of the window also publishes `windowSafeAreaChanged` under a scaling that shows more or less of the design, such as `expand`, `fill`, `fitWidth` and `none`. The events of outputs, `outputShown`, `outputHidden`, `outputResized`, `outputClosed` and `outputInput`, follow the windows of the outputs of the app wherever the platform has outputs, as the [displays guide](../platform/displays.md) describes. The events `backgroundTaskStarted` and `backgroundTaskEnded` follow the [background tasks](#background-tasks) that plugins start where the system wakes apps for them. The event `systemLanguagesChanged` follows the languages that the person prefers, from the source of each platform that the [localization guide](localization.md#where-the-languages-come-from) lists.

The other events come from the engine itself and fire the same way everywhere: `appStarted`, `appStopping`, `appErrorRaised`, `appRecovered`, `paused`, `unpaused`, every scene event, `pluginStarted`, `pluginStopped`, `autoloadStarted`, `autoloadStopped`, `guiMounted`, `guiUnmounted`, `screenAppeared`, `screenDisappeared`, `languageChanged`, `graphicsChanged`, `graphicsRestored`, `saveSlotWritten`, `breadcrumbAdded`, the asset events, the events of content updates, `contentUpdateAvailable`, `contentUpdateReady`, `contentUpdateFailed` and `contentRecovered`, `moduleReloaded`, `objectCreated`, `objectDestroyed` and the WebSocket events.

### macOS

| Event | Source |
| --- | --- |
| `appActive`, `appInactive` | The window becoming and stopping being the key window, such as when another app or window comes to the front or the app hides with Command+H. |
| `appBackground` | The window minimized into the Dock. The app comes back when the window is restored. |
| `appLowMemory` | The memory pressure of the system, which a dispatch source follows, at the warning and at the critical level, as `'warning'` and `'critical'`. |
| `appQuitRequested` | The close button of the window, Quit in the menu, Command+Q, the Dock and logging out, as the [desktop guide](../platform/desktop.md#menus-and-quitting) describes. |
| `fileOpened` | The files of the types of `CFBundleDocumentTypes`, which the application delegate receives, for an app bundle. |
| `filesDragged` | Where those files are while the person drags them over the window, and that they left it. |
| `filesDropped` | The files and folders that a person drags from the Finder or another app and drops on the window of the app. |
| `linkOpened` | The links of the schemes of `CFBundleURLTypes`, which the application delegate receives, for an app bundle. The desktop player has no bundle, so no scheme opens it. |
| `windowResized`, `windowFocusGained`, `windowFocusLost`, `windowFullscreenChanged` | The window, resized by the player or the app, its key state and its full screen mode. |
| `windowOrientationChanged`, `windowFoldChanged` | Never from the device, because a desktop window counts as landscape and no Mac folds. |
| `windowSafeAreaChanged` | The camera housing of a Mac with a notch, for a full screen or borderless window that reaches it, the native views of plugins and the new sizes of the window. |
| `windowCutoutsChanged` | The camera housing of a Mac with a notch, for a full screen or borderless window that reaches it. |
| `windowMoved` | The moves of the window, through AppKit. |
| `displayConnected`, `displayDisconnected`, `displayChanged`, `windowDisplayChanged` | The changes of the screens and their work areas, through AppKit, and the screen of the window. |
| `keyboardShown`, `keyboardHidden` | Never, because a Mac types with its keyboard and has no keyboard on the screen. |
| `networkOnline`, `networkOffline` | The path monitor of the Network framework. |
| `audioInterrupted`, `audioResumed` | Never, because macOS does not interrupt the audio of apps. |
| `audioRouteChanged` | A change of the default output device of Core Audio, such as headphones plugged in. |
| `systemThemeChanged`, `batteryChanged` | The appearance of the app and the power sources of the Mac, as [`haylen.system`](../lua-api/system.md#platforms) describes. |
| `powerSavingChanged`, `timeZoneChanged` | The low power mode of `NSProcessInfo` and the time zone of the system, as [`haylen.system`](../lua-api/system.md#platforms) describes. |
| `thermalStateChanged` | The thermal state of `NSProcessInfo`, with every change. |
| `accessibilitySettingsChanged` | The display options of the accessibility settings and the state of VoiceOver, as [`haylen.accessibility`](../lua-api/accessibility.md#platforms) describes. |
| `gamepadConnected`, `gamepadDisconnected` | The gamepad API of SDL, which reads GameController and HID controllers. |

### Windows

| Event | Source |
| --- | --- |
| `appActive`, `appInactive` | The window gaining and losing the keyboard focus. |
| `appBackground` | The window minimized into the taskbar. The app comes back when the window is restored. |
| `appLowMemory` | The memory resource notification of the system, once each time the available memory falls below its low threshold, as `'warning'`, since Windows tells no critical level. |
| `appQuitRequested` | The close button of the window, Alt+F4, and the end of the session as the person signs out, shuts Windows down or starts it again. |
| `fileOpened` | The files of the types that the installer or `run` registers, whose path a new process of the app hands to the one that runs, as it hands a link. |
| `filesDragged` | Where those files are while the person drags them over the window, and that they left it. |
| `filesDropped` | The files and folders that a person drags from the Explorer or another app and drops on the window of the app. |
| `linkOpened` | The links of the schemes that the installer or `run` registers, which a new process of the app hands to the one that runs through its named pipe, as the [distribution guide](../tools/distribution.md) describes. |
| `windowResized`, `windowFocusGained`, `windowFocusLost`, `windowFullscreenChanged` | The window, resized by the player or the app, its focus and its full screen mode. |
| `windowOrientationChanged`, `windowFoldChanged` | Never from the device, because a desktop window counts as landscape and Windows offers desktop apps no API for the fold of a device. |
| `windowSafeAreaChanged` | The native views of plugins and the new sizes of the window, because nothing of the system covers a window. |
| `windowCutoutsChanged` | Never from the device, because nothing of the system cuts into a window. |
| `windowMoved` | The moves of the window, through the messages of the window. |
| `displayConnected`, `displayDisconnected`, `displayChanged`, `windowDisplayChanged` | The changes of the displays, their settings and the work area, through the messages of the window, and the monitor of the window. |
| `keyboardShown`, `keyboardHidden` | Never, because the engine follows no keyboard on the screen on Windows. |
| `networkOnline`, `networkOffline` | The network list manager, which tells whether any network gives the device IPv4 or IPv6 connectivity. |
| `audioInterrupted`, `audioResumed` | Never, because Windows does not interrupt the audio of apps. |
| `audioRouteChanged` | A change of the default output device of WASAPI. |
| `systemThemeChanged`, `batteryChanged` | The app theme of the personalization settings and the power status of the system, as [`haylen.system`](../lua-api/system.md#platforms) describes. |
| `powerSavingChanged`, `timeZoneChanged` | The battery saver of the power status and the time changes that the window hears, as [`haylen.system`](../lua-api/system.md#platforms) describes. |
| `thermalStateChanged` | Never, because Windows tells apps nothing about how hot the device runs, so `system.thermalState()` stays `'unknown'`. |
| `accessibilitySettingsChanged` | The accessibility settings, the transparency effects of the personalization settings and the system colors of a contrast theme, as [`haylen.accessibility`](../lua-api/accessibility.md#platforms) describes. |
| `gamepadConnected`, `gamepadDisconnected` | The gamepad API of SDL, which reads XInput, Windows.Gaming.Input, raw input and HID controllers. |

### Linux

| Event | Source |
| --- | --- |
| `appActive`, `appInactive` | The window gaining and losing the keyboard focus. |
| `appBackground` | The window minimized, which X11 reports as hidden. The app comes back when the window is restored. |
| `appLowMemory` | The memory monitor of GIO, from GLib 2.64 on, whose low and medium levels arrive as `'warning'` and whose critical level as `'critical'`. |
| `appQuitRequested` | The close button of the window and the close shortcut of the window manager, usually Alt+F4. |
| `fileOpened` | The files of the MIME types of the desktop entry, which a new process of the app hands to the one that runs, as it hands a link. |
| `filesDragged` | Where those files are while the person drags them over the window, and that they left it. |
| `filesDropped` | The files and folders that a person drags from the file manager or another app and drops on the window of the app, on X11 and on Wayland. |
| `linkOpened` | The links of the schemes of the desktop entry, which a new process of the app hands to the one that runs through the session bus, as the [distribution guide](../tools/distribution.md) describes. |
| `windowResized`, `windowFocusGained`, `windowFocusLost`, `windowFullscreenChanged` | The window, resized by the player or the app, its focus and its full screen mode. |
| `windowOrientationChanged`, `windowFoldChanged` | Never from the device, because a desktop window counts as landscape and Linux desktops report no folds to windows. |
| `windowSafeAreaChanged` | The native views of plugins and the new sizes of the window, because nothing of the system covers a window. |
| `windowCutoutsChanged` | Never from the device, because nothing of the system cuts into a window. |
| `windowMoved` | The moves of the window, through X11. |
| `displayConnected`, `displayDisconnected`, `displayChanged`, `windowDisplayChanged` | The changes of the monitors of RandR and the work area, through X11, and the monitor that holds most of the window. A Wayland session without X11 reports the outputs that the compositor announces, through SDL. |
| `keyboardShown`, `keyboardHidden` | Never, because the engine follows no keyboard on the screen on Linux. |
| `networkOnline`, `networkOffline` | The network monitor of GIO. Without GIO, `haylen.networkState()` stays `'unknown'`. |
| `audioInterrupted`, `audioResumed` | Never, because Linux does not interrupt the audio of apps. |
| `audioRouteChanged` | A stream that PulseAudio, or PipeWire through it, moves to another output. |
| `systemThemeChanged`, `batteryChanged` | The color scheme of the settings portal and the power supplies of the system, as [`haylen.system`](../lua-api/system.md#platforms) describes. |
| `powerSavingChanged`, `timeZoneChanged` | The power profile monitor of GIO, from GLib 2.70 on, and the link `/etc/localtime`, as [`haylen.system`](../lua-api/system.md#platforms) describes. |
| `thermalStateChanged` | Never, because Linux offers apps no thermal state of the system, so `system.thermalState()` stays `'unknown'`. The thermal zones of the kernel give temperatures, but not how the system judges them. |
| `accessibilitySettingsChanged` | The appearance settings of the settings portal and the text scaling factor of the GNOME interface settings, as [`haylen.accessibility`](../lua-api/accessibility.md#platforms) describes. |
| `gamepadConnected`, `gamepadDisconnected` | The gamepad API of SDL, which reads the event devices under `/dev/input` and HID controllers. |

### iOS and iPadOS

| Event | Source |
| --- | --- |
| `appActive`, `appInactive` | The scene of the app becoming and resigning active, such as under the app switcher, Control Center, the Notification Center, a phone call or Siri. An interruption of the audio session alone pauses the voices without changing the state, because iOS does not always report its end. |
| `appBackground` | The scene in the background, such as after Home, another app or the lock of the device. |
| `appLowMemory` | The memory warnings of UIKit. |
| `appQuitRequested` | Never from the system, because iOS apps never quit on request: the system ends them in the background. |
| `fileOpened` | The copies in `Documents/Inbox` of the files of the types of `CFBundleDocumentTypes`, which the scene of the app receives. |
| `filesDragged` | Never. The app hears of the files as they fall. |
| `filesDropped` | The files that a person drags from another app and drops on the app, of which the app gets copies in its temporary folder. On an iPad the other app sits beside this one. On an iPhone one finger holds the file while another finger opens this app. A text, a link or a folder that the person drags reaches no app. |
| `linkOpened` | The links of the schemes of `CFBundleURLTypes` and the universal links, which the scene of the app receives. |
| `windowResized` | The view of the app, such as a rotation or a new size of an iPad window. |
| `windowFocusGained`, `windowFocusLost` | The scene becoming and resigning active. |
| `windowFullscreenChanged` | Never, because the app always fills its window. |
| `windowOrientationChanged` | The interface orientation of the scene. |
| `windowFoldChanged` | The fold of a foldable iPhone, from the division region of the view of the window and its hinge, from iOS 27.1 on. |
| `windowSafeAreaChanged` | The safe area insets of the view, such as a rotation that moves the notch or the Dynamic Island, and the native views of plugins. |
| `windowCutoutsChanged` | The regions of the view that the notch, the Dynamic Island and the other elements of the screen occlude, which UIKit reports after each layout. |
| `windowMoved` | Never, because the window has no desktop. |
| `displayConnected`, `displayDisconnected`, `displayChanged`, `windowDisplayChanged` | The scenes of external displays that connect and disconnect, and the screen of the window, which Stage Manager on an iPad can move to an external display. |
| `keyboardShown`, `keyboardHidden` | The keyboard notifications of UIKit while a text field edits. |
| `networkOnline`, `networkOffline` | The path monitor of the Network framework. |
| `audioInterrupted`, `audioResumed` | The interruptions of the audio session, such as a phone call, an alarm or Siri. |
| `audioServicesReset` | The media services of the audio session that restart. |
| `audioRouteChanged` | The route changes of the audio session, such as headphones unplugged. |
| `systemThemeChanged`, `batteryChanged` | The trait collection of the app and the battery of the device, as [`haylen.system`](../lua-api/system.md#platforms) describes. |
| `powerSavingChanged`, `timeZoneChanged` | The low power mode of `NSProcessInfo` and the time zone of the system. |
| `thermalStateChanged` | The thermal state of `NSProcessInfo`, with every change. |
| `accessibilitySettingsChanged` | The settings of `UIAccessibility` and the preferred content size of the app, as [`haylen.accessibility`](../lua-api/accessibility.md#platforms) describes. |
| `gamepadConnected`, `gamepadDisconnected` | GameController. |

### tvOS

| Event | Source |
| --- | --- |
| `appActive`, `appInactive` | The scene of the app becoming and resigning active, such as under the Control Center of the TV. An interruption of the audio session alone pauses the voices without changing the state, because tvOS does not always report its end. |
| `appBackground` | The scene in the background, such as after the TV button or another app. |
| `appLowMemory` | The memory warnings of UIKit. |
| `appQuitRequested` | Never from the system, because tvOS apps never quit on request. |
| `filesDragged` | Never, because an Apple TV shows people no files. |
| `filesDropped` | Never, because an Apple TV shows people no files. |
| `linkOpened` | The links of the schemes of `CFBundleURLTypes`, which the scene of the app receives. |
| `windowResized` | The view of the app. |
| `windowFocusGained`, `windowFocusLost` | The scene becoming and resigning active. |
| `windowFullscreenChanged`, `windowOrientationChanged`, `windowFoldChanged` | Never from the device, because the app always fills the TV in landscape. |
| `windowSafeAreaChanged` | The safe area insets of the view, the overscan margins of the TV, and the native views of plugins. |
| `windowCutoutsChanged` | Never from the device, because nothing cuts into the picture of a TV. |
| `windowMoved` | Never, because the window has no desktop. |
| `displayConnected`, `displayDisconnected`, `displayChanged`, `windowDisplayChanged` | Never, because the TV is the only display of the app. |
| `keyboardShown`, `keyboardHidden` | Never, because the keyboard of tvOS is a screen of the system over the app, which covers no part of it. |
| `networkOnline`, `networkOffline` | The path monitor of the Network framework. |
| `audioInterrupted`, `audioResumed` | The interruptions of the audio session. |
| `audioServicesReset` | The media services of the audio session that restart. |
| `audioRouteChanged` | The route changes of the audio session. |
| `systemThemeChanged`, `batteryChanged` | The trait collection of the app. `batteryChanged` never fires, since a TV runs on mains power. |
| `powerSavingChanged`, `timeZoneChanged` | The time zone of the system. `powerSavingChanged` never fires, since a TV has no low power mode. |
| `thermalStateChanged` | The thermal state of `NSProcessInfo`, with every change. |
| `accessibilitySettingsChanged` | The settings of `UIAccessibility` and the preferred content size of the app, as [`haylen.accessibility`](../lua-api/accessibility.md#platforms) describes. |
| `gamepadConnected`, `gamepadDisconnected` | GameController, the Siri Remote included. |

### visionOS

| Event | Source |
| --- | --- |
| `appActive`, `appInactive` | The scene of the app becoming and resigning active. An interruption of the audio session alone pauses the voices without changing the state, as on iOS. |
| `appBackground` | The scene in the background, such as when the person goes back to the Home View. |
| `appLowMemory` | The memory warnings of UIKit. |
| `appQuitRequested` | Never from the system, because visionOS apps never quit on request. |
| `fileOpened` | The copies in `Documents/Inbox` of the files of the types of `CFBundleDocumentTypes`, which the scene of the app receives. |
| `filesDragged` | Never. The app hears of the files as they fall. |
| `filesDropped` | The files that a person drags from the window of another app and drops on the window of the app, of which the app gets copies in its temporary folder. A text, a link or a folder that the person drags reaches no app. |
| `linkOpened` | The links of the schemes of `CFBundleURLTypes` and the universal links, which the scene of the app receives. |
| `windowResized` | The window of the app, which the person resizes in the space around them, and the sizes that the app asks for with [`window.setFrame`](../lua-api/window.md#windowsetframeframe). |
| `windowFocusGained`, `windowFocusLost` | The scene becoming and resigning active. |
| `windowFullscreenChanged`, `windowOrientationChanged`, `windowFoldChanged` | Never from the device, because the app always fills its window, which counts as landscape. |
| `windowSafeAreaChanged` | The safe area insets of the window and the native views of plugins. |
| `windowCutoutsChanged` | Never from the device, because nothing cuts into the window of an app. |
| `windowMoved` | Never, because the window has no desktop. |
| `displayChanged` | The window of the app, which is its one display, `main`, as its size or its safe area changes. |
| `displayConnected`, `displayDisconnected`, `windowDisplayChanged` | Never, because visionOS has no screens and the window of the app is its only display. |
| `keyboardShown`, `keyboardHidden` | Never, because the keyboard of visionOS floats apart from the window of the app and covers none of it. |
| `networkOnline`, `networkOffline` | The path monitor of the Network framework. |
| `audioInterrupted`, `audioResumed` | The interruptions of the audio session. |
| `audioServicesReset` | The media services of the audio session that restart. |
| `audioRouteChanged` | The route changes of the audio session. |
| `systemThemeChanged`, `batteryChanged` | The trait collection of the app, whose changes visionOS reports to a handler that a view registers, and the battery of the device, as [`haylen.system`](../lua-api/system.md#platforms) describes. |
| `powerSavingChanged`, `timeZoneChanged` | The low power mode of `NSProcessInfo` and the time zone of the system. |
| `thermalStateChanged` | The thermal state of `NSProcessInfo`, with every change. |
| `accessibilitySettingsChanged` | The settings of `UIAccessibility` and the preferred content size of the app, as [`haylen.accessibility`](../lua-api/accessibility.md#platforms) describes. |
| `gamepadConnected`, `gamepadDisconnected` | GameController. |

### Mac Catalyst

| Event | Source |
| --- | --- |
| `appActive`, `appInactive` | The scene of the app becoming and resigning active, such as when another app comes to the front. |
| `appBackground` | The scene in the background, such as a minimized window. |
| `appLowMemory` | The memory warnings of UIKit. |
| `appQuitRequested` | The close button of the window. A Mac Catalyst app draws in one window, so it quits when the window closes, as a Mac app of one window does, while UIKit would keep its process running without a window. Quit and Command+Q end the app without asking it, and the engine then stops the app through its [lifecycle](#start-frames-and-stop). |
| `fileOpened` | The copies of the files of the types of `CFBundleDocumentTypes`, which the scene of the app receives. |
| `filesDragged` | Never. The app hears of the files as they fall. |
| `filesDropped` | The files that a person drags from the Finder or another app and drops on the window of the app, of which the app gets copies in its temporary folder. A text, a link or a folder that the person drags reaches no app. |
| `linkOpened` | The links of the schemes of `CFBundleURLTypes` and the universal links, which the scene of the app receives. |
| `windowResized` | The window, resized by the player. |
| `windowFocusGained`, `windowFocusLost` | The scene becoming and resigning active. |
| `windowFullscreenChanged`, `windowOrientationChanged`, `windowFoldChanged` | Never from the device, because the engine runs the window as the iPad window it is, which counts as landscape. |
| `windowSafeAreaChanged` | The safe area insets of the view and the native views of plugins. |
| `windowCutoutsChanged` | Never from the device, because UIKit reports no cutouts for a Mac Catalyst window. |
| `windowMoved` | Never, because UIKit places Mac Catalyst windows on the desktop without telling apps where. |
| `displayConnected`, `displayDisconnected`, `displayChanged`, `windowDisplayChanged` | Never, because UIKit shows a Mac Catalyst app only the screen of its window. |
| `keyboardShown`, `keyboardHidden` | Never, because a Mac has no keyboard on the screen. |
| `networkOnline`, `networkOffline` | The path monitor of the Network framework. |
| `audioInterrupted`, `audioResumed` | The interruptions of the audio session, which the Mac rarely sends. |
| `audioServicesReset` | The media services of the audio session that restart. |
| `audioRouteChanged` | The route changes of the audio session. |
| `systemThemeChanged`, `batteryChanged` | The trait collection of the app and the power sources of the Mac, as [`haylen.system`](../lua-api/system.md#platforms) describes. |
| `powerSavingChanged`, `timeZoneChanged` | The low power mode of `NSProcessInfo` and the time zone of the system. |
| `thermalStateChanged` | The thermal state of `NSProcessInfo`, with every change. |
| `accessibilitySettingsChanged` | The settings of `UIAccessibility` and the preferred content size of the app, as [`haylen.accessibility`](../lua-api/accessibility.md#platforms) describes. |
| `gamepadConnected`, `gamepadDisconnected` | GameController. |

### Android

| Event | Source |
| --- | --- |
| `appActive`, `appInactive` | The window of the activity gaining and losing the focus, such as under a dialog, a message, the notification shade or a permission prompt, and the audio focus taken by another app. |
| `appBackground` | The activity paused, in the background and under every activity over the app, such as a document picker or a screen of a plugin. |
| `appLowMemory` | The trim memory callbacks of the activity, at every level but the one that only says the interface is hidden. The levels at which Android ends processes soon, a running app on a device that is about to end background processes and a cached app that is next to end, arrive as `'critical'`, and the others as `'warning'`. Android 14 and later send only the level of the background. |
| `appQuitRequested` | Never from the system, because back on the root screen and the recent apps close the activity, which stops the app through the [lifecycle](#start-frames-and-stop) unless a plugin holds the engine. |
| `fileOpened` | The copies of the files of the MIME types that plugins declare, which `HaylenLinkActivity` makes in the cache of the app. |
| `filesDragged` | Never. The app hears of the files as they fall. |
| `filesDropped` | The files that a person drags from another app that shows beside this one, in split screen or in windows, and drops on the app, of which the app gets copies in its cache. The app reads them through the permissions of that one drop, so it declares none. A text that the person drags reaches no app. A TV and a watch show one app at a time, so no file falls there. |
| `linkOpened` | The links that `HaylenLinkActivity` receives through the intent filters that plugins declare on it, the App Links among them. |
| `windowResized` | The surface of the activity, such as a rotation, the split screen or a foldable that folds. |
| `windowFocusGained`, `windowFocusLost` | The window of the activity gaining and losing the focus. |
| `windowAttached`, `windowDetached` | A `HaylenActivity` that joins the engine that a hold of a plugin keeps, and one that Android destroys while a hold lasts, as [the engine without a window](#the-engine-without-a-window) describes. |
| `windowFullscreenChanged` | Never, because the app always fills its window. |
| `windowOrientationChanged` | The configuration of the activity. |
| `windowFoldChanged` | Jetpack WindowManager, on foldable and dual-screen devices, as [folds and dual screens](../lua-api/window.md#folds-and-dual-screens) describes. |
| `ambientChanged` | The ambient lifecycle observer of the library `haylen-wear` on a watch, as [the ambient mode](../lua-api/window.md#ambient-mode) describes. |
| `windowSafeAreaChanged` | The insets of the cutout, of the status bar and the navigation bar while they show and of the system bars that stay visible, and the native views of plugins. |
| `windowCutoutsChanged` | The display cutout of the window, such as the hole of a camera. |
| `windowMoved` | Never, because the window has no desktop. |
| `displayConnected`, `displayDisconnected`, `displayChanged`, `windowDisplayChanged` | The display manager, which reports external displays, cast screens and secondary screens that connect, disconnect or change, and the display of the activity. |
| `keyboardShown`, `keyboardHidden` | The insets of the input method while a text field edits. |
| `networkOnline`, `networkOffline` | The connectivity manager, with the permission `ACCESS_NETWORK_STATE`. |
| `audioInterrupted`, `audioResumed` | The audio focus, which another app takes for a call, an alarm or its own sound. |
| `audioFocusChanged` | Each loss and each gain of the audio focus, as the activity reports it. |
| `audioRouteChanged` | The AAudio stream that the system moves to another output. |
| `systemThemeChanged`, `batteryChanged` | The night mode of the configuration and the battery broadcast, as [`haylen.system`](../lua-api/system.md#platforms) describes. |
| `powerSavingChanged`, `timeZoneChanged` | The battery saver of the power manager and the broadcast of a new time zone, heard for the whole process. |
| `thermalStateChanged` | The thermal status of the power manager, from Android 10 on, heard for the whole process. Older versions report none, so `system.thermalState()` stays `'unknown'` there. |
| `accessibilitySettingsChanged` | The text sizes of the font scale of the configuration, the animator duration scale, the contrast of the UI mode and touch exploration, as [`haylen.accessibility`](../lua-api/accessibility.md#platforms) describes. |
| `gamepadConnected`, `gamepadDisconnected` | The input devices that Android adds and removes, with the name of each controller, and a controller whose first event comes before Android tells of it. The remote of an Android TV reports the directional pad as keys, so it is no gamepad. |

### Web

| Event | Source |
| --- | --- |
| `appActive`, `appInactive` | The window of the page gaining and losing the focus. |
| `appBackground` | A hidden tab, through `visibilitychange`, a page that goes away or that the browser freezes, through `pagehide` and `freeze`, and the request `pause` of the [editor contract](../tools/build.md#the-editor-contract) of the page. |
| `appLowMemory` | Never, because browsers tell pages nothing about memory pressure. |
| `appQuitRequested` | Never from the browser, because a page that closes cannot wait for the app. |
| `fileOpened` | The copies of the files of the `file_handlers` of the manifest, which the page receives from the Launch Handler API of an installed web app. |
| `filesDragged` | Never. The app hears of the files as they fall. |
| `filesDropped` | The files that a person drops on the canvas, which the page copies into its memory. The page takes them in both of its modes, and a file that falls beside the canvas is refused, so the browser never opens it in the place of the app. A folder reaches no app, and the console names it. |
| `linkOpened` | The links that the page or the web module of a plugin hands over with `openLink` of the [runtime API](../tools/build.md#runtime-api), such as a link of the scheme of a plugin that the hash of the page address stands in for, since a page is the link that opened it. |
| `windowResized` | The size of the canvas, which a `ResizeObserver` follows. |
| `windowFocusGained`, `windowFocusLost` | The window of the page gaining and losing the focus. |
| `windowFullscreenChanged` | The Fullscreen API. |
| `windowOrientationChanged` | The Screen Orientation API, or the `orientation` media query. |
| `windowFoldChanged` | The Viewport Segments and Device Posture APIs where the browser offers them, as [folds and dual screens](../lua-api/window.md#folds-and-dual-screens) describes. |
| `windowSafeAreaChanged` | The part of the CSS `env(safe-area-inset-*)` insets that covers the canvas, and the native views of plugins. |
| `windowCutoutsChanged` | Never from the device, because browsers tell pages only the insets of the safe area and no shapes of cutouts. |
| `windowMoved` | Never, because a page has no place on a desktop. |
| `displayConnected`, `displayDisconnected`, `displayChanged`, `windowDisplayChanged` | The change of the screen of the page, and once the person lets the page see every screen through `display.requestEveryScreenAsync`, the changes of the screens of the Window Management API. |
| `keyboardShown`, `keyboardHidden` | The `visualViewport` of the page while a text field edits on a phone or a tablet. |
| `networkOnline`, `networkOffline` | The `online` and `offline` events of the browser. |
| `audioInterrupted`, `audioResumed` | The interruptions that the audio session of the page tells, in a browser that has one, such as Safari. Other browsers suspend the audio of the page without telling it why, and the runtime resumes it at the next tap, click or key, as the [audio guide](../audio/audio.md#sessions-and-interruptions) describes. |
| `audioRouteChanged` | A new output of the audio context of the page through `sinkchange`, a change of the media devices of the system through `devicechange`, which browsers report without saying which device came or went, so a microphone that comes or goes counts too, and other speakers of the destination of the context. The first speakers that the page learns, once the first output of the app made its audio context, are no change. |
| `audioUnlocked` | The first tap, click or key on the page, after which the browser lets the audio play, as the [audio guide](../audio/audio.md#the-browser) describes. |
| `systemThemeChanged`, `batteryChanged` | The `prefers-color-scheme` media query and the Battery Status API, as [`haylen.system`](../lua-api/system.md#platforms) describes. |
| `powerSavingChanged` | Never, because browsers tell pages nothing about the power saving mode of the system. |
| `thermalStateChanged` | Never, because browsers tell pages nothing about how hot the device runs, so `system.thermalState()` stays `'unknown'`. |
| `timeZoneChanged` | The time zone of `Intl`, which the page reads again each time it becomes visible or its window takes the focus, since browsers announce no change of the zone. |
| `accessibilitySettingsChanged` | The media queries of reduced motion, contrast, transparency and forced colors, the system colors of CSS and the default font size of the browser, as [`haylen.accessibility`](../lua-api/accessibility.md#platforms) describes. |
| `gamepadConnected`, `gamepadDisconnected` | The Gamepad API of the browser, once a button of the gamepad is pressed. A runtime on the page reads it through the gamepad API of SDL, and in the [Worker mode](../tools/build.md#hosting-the-runtime) the page reads the controllers of the standard mapping at every animation frame and posts them to the worker. |

## Assets, connections and objects

Assets, sockets and engine objects announce their life as events as well.

- **Assets.** The event `assetLoaded` follows an asset into the cache of [`haylen.assets`](../lua-api/assets.md). The event `assetUnloaded` follows the moment its last holder lets it go, whether a script, a sprite or the last preload group that held it. The event `assetReloaded` follows a changed file that hot reload applied to a live asset. The event `assetChanged` follows a changed file that left behind a live asset of a type that cannot update in place. The asset manager learns about a release wherever it happens, even inside the garbage collector or on a worker thread. So these events are queued and arrive at the end of the frame, in the order they happened.
- **WebSockets.** Every WebSocket of [`haylen.net`](../lua-api/net.md) publishes `webSocketConnected` when it opens and `webSocketDisconnected` when an open connection ends. A socket opened with reconnection publishes `webSocketReconnecting` each time it plans an attempt, with the attempt number and the wait before it, until a connection opens again or it gives up.
- **Objects.** The debug statistics count objects by type: every userdata type exported to Lua that holds something to free, and engine resources such as textures, fonts, sounds, bodies, emitters, GUIs and tweens. While object events are on, every creation and destruction also publishes `objectCreated` or `objectDestroyed` with the type name, queued for the end of the frame. Turn them on with `debug.setObjectEvents(true)` or `debug.objectEvents` in `haylen.json`. They are off by default, because a busy app creates many objects every frame.

```lua
local haylen = require('haylen')
local debugging = require('haylen.debug')
local events = require('haylen.events')

events.on('assetUnloaded', function(asset)
    print('Freed the ' .. asset.type .. ' ' .. asset.path .. '.')
end)

events.on('webSocketDisconnected', function(socket)
    print('Lost ' .. socket.url .. ' with code ' .. socket.code .. '.')
end)

debugging.setObjectEvents(true)
events.on('objectCreated', function(object)
    if object.type == 'haylen.Sprite2D' then
        print('A sprite was created.')
    end
end)
```

## Scene lifecycle

Scenes live on a stack. Every change of the stack, `push`, `replace`, `pop`, `popTo` and `popToRoot`, runs through one pipeline:

1. The transition takes the current scene off the screen.
2. The next scene loads in the background in its `load` hook, with progress and, if you want, behind a loading view.
3. The next scene enters.
4. The transition shows it.

The [`haylen.scene`](../lua-api/scene.md) reference lists the operations, the options and the hooks in full.

### States

Every scene goes through the same states, which `scene.state(scene)` and `Scene::getState()` return.

| State | Reached when | Hook | Event |
| --- | --- | --- | --- |
| `created` | A change or a preload takes the scene. | None. | None. |
| `loading` | Its load starts. | `load` | `sceneLoading` |
| `loaded` | Its load finished. | None. | `sceneLoaded` |
| `entering` | It enters the stack, or comes back to the top. | `enter`, or `uncovered` | `sceneEntered`, or `sceneUncovered` |
| `active` | The transition that shows it finished. | `enterTransitionFinished` | `sceneEnterTransitionFinished` |
| `covered` | Another scene is pushed on top of it. | `covered` | `sceneCovered` |
| `exiting` | A change starts taking it off the stack. | `exitTransitionStarted` on the top scene | `sceneExitTransitionStarted` |
| `exited` | It left the stack. | `exit` | `sceneExited` |
| `unloaded` | It released what it loaded: right after `exit`, after a failed load, or when its preload was cancelled. | `unload` | `sceneUnloaded` |

A scene that unloaded can load again, since the same scene table may be pushed again later. Every scene that started loading unloads exactly once. So `unload` pairs with `load` the way `exit` pairs with `enter`, and it also releases a load that stopped half way.

### Effects that cover the screen

The fade and the other effects that show one scene at a time work in three phases. Their out phase hides the current scene. Then they keep the screen covered while the next scene loads. Their in phase shows the next scene.

- The next scene of a `replace` loads only once the replaced scene unloaded at full cover, for a lower peak of memory. The engine lets go of the scene then and frees what only its fields held, such as its textures, before that load starts.
- The next scene of a `push` starts loading when the out phase starts, and so does the next scene of a `replace` whose `unloadBeforeLoad` is `false`. Such a replaced scene stays until the next scene loaded, and exits right before the next scene enters.

This timeline shows a `replace` with a fade and a loading view.

```text
scene.replace(game, {duration = 1, loading = view, loadingDelay = 0.2, minLoadingTime = 0.5})

  time   menu (on top)              game (next)                  screen                          events
  ----   -------------------------  ---------------------------  ------------------------------  -----------------------------------------
  0      exitTransitionStarted                                    out: the menu fades out          sceneExitTransitionStarted menu
                                                                                                   transitionOutStarted
  ...    update, render                                           the menu, fading
  0.5    exit                                                     full cover                       transitionOutFinished, sceneExited menu
         unload                     load starts                                                    sceneUnloaded menu, sceneLoading game
  ...                               load runs, :await()           the covered frame
  0.7                               progress reaches the view     view:enter, then view:update     (the view appears after loadingDelay)
  ...                               loaded                        the view stays its minimum time  sceneLoaded game
  1.2                                                             the view fades out
  1.45                              enter                         view:exit, in starts             sceneEntered game
                                                                                                   transitionInStarted
  ...                               update, render                the game fades in
  1.95                              enterTransitionFinished       the change ended                 transitionInFinished
                                                                                                   sceneEnterTransitionFinished game
```

While the screen stays covered, the effect draws at its switch point with the last frame of the outgoing scenes and no scene at all. So the transition itself is the loading screen when the change has no loading view, and waiting costs almost no GPU work. The drawing of the plugins, the autoloads and the GUIs of no scene goes with the current scenes: into the outgoing image during the out phase, over the covered frame while the screen stays covered, and into the incoming image during the in phase. An effect that shows both scenes keeps the GUIs of no scene on the screen above it instead. The hook `overlay` of an autoload always draws on the screen above the effect, so what it shows, such as a clock or a frame counter, never moves with the scenes.

Once the load is done and the loading view stayed its minimum time, the view fades out into the covered frame over `loadingFadeOut` seconds, `0.25` by default. So the in phase starts from the covered frame without a cut. During the fade, the view, the autoloads and the GUIs draw over the covered frame into an image of their own. The effect blends that image over the covered frame with the opacity that is left. A `loadingFadeOut` of `0` takes the view away at once. A view over the current scenes goes away at once too, since the scenes under it keep running. That is the case before an effect that shows both scenes, or in a change without an effect.

A scene that a push covers receives `covered` only at full cover, and `uncovered` when the pushed scene pops. Popped scenes exit and unload at full cover, while the scene below them receives `uncovered`.

### Effects that show both scenes

Crossfades, slides, pushes and the other effects that show both scenes at once load first. The current scenes stay on the screen and keep running meanwhile, with the loading view over them and their GUIs once its delay passed. The GUIs of no scene, such as a GUI that the loading view mounts itself, draw over the view. A change without a transition loads the same way, and then it switches within one update in this order: `exitTransitionStarted` on the top scene, the exits and unloads, `covered` or `uncovered`, `enter` and `enterTransitionFinished`. A change without an effect publishes no transition events.

```text
scene.replace(game, {effect = 'slideIn', duration = 0.5})

  time   menu (on top)              game (next)                  screen                          events
  ----   -------------------------  ---------------------------  ------------------------------  -----------------------------------------
  0      update, render             load starts                  the menu                         sceneLoading game
  ...    update, render             load runs, :await()          the menu, and the view if any
  0.3                               loaded                                                         sceneLoaded game
         exitTransitionStarted      enter                        the effect starts                sceneExitTransitionStarted menu
                                                                                                   sceneEntered game, transitionOutStarted, transitionInStarted
  ...    render (outgoing image)    update, render (incoming)    both scenes, each in its image
  0.8    exit, unload               enterTransitionFinished      exit point at the end            sceneExited menu, sceneUnloaded menu
                                                                                                   transitionOutFinished, transitionInFinished
                                                                                                   sceneEnterTransitionFinished game
```

The scenes that leave the stack exit at the exit point of the effect, in the update that reaches it and before that frame draws. So nothing draws them after they exit. The GUIs that a scene owns go into its image, so the GUIs of the menu leave with the menu and never show over the game, and they take no input while they leave. A scene that a push covers keeps its GUIs mounted, and they show again when the scene is on top.

### Loading, preloading and errors

The `load` hook runs as a task that the scene owns. So it can wait on promises with `:await()`, and it can also return a promise. Its load context, a [`SceneLoad`](../lua-api/scene.md#sceneload), does three things:

- `context:progress(value, message)` reports progress.
- `context.parameters` holds the `parameters` of the change, data that a scene of C++ reads as a `core::Variant`, as the [scene reference](../lua-api/scene.md#parameters) describes.
- `context:preloadAsync(groups)` preloads asset groups, and their progress folds into the progress of the load.

The asset manager decodes on the worker pools and creates GPU resources within the upload budget of each frame. So the frame never stalls, and the in phase stays smooth right after the load.

The function `scene.preloadAsync(scene, options)` starts a load in the background without changing the stack. A later change that takes the scene is then instant, or waits only for the rest of its load. Preloaded groups whose assets download later bring them first, as the [loading guide](../content/loading.md#scenes) describes.

A load fails when `load` raises, when the promise it returned rejects, or when an asset of a group it preloads fails. A failed load unloads the scene, publishes `sceneLoadFailed`, and ends the change without the scene. A listener that consumes `sceneLoadFailed` takes the failure, so nothing else reports it, and it may send the app to another scene. Otherwise:

- When the scene that was on top is still alive, the change keeps it. An effect that covers the screen shows it again, and the scene receives `enterTransitionFinished`. The failure goes to the log.
- When that scene already unloaded, the failure goes to the error screen.

### Queues, the pause and the background

- **The queue.** Changes requested during a change wait for it, in the order they were requested. That includes changes that its hooks and the listeners of its events request. A scene that asks in its update hooks, or in a component of its nodes, asks again in every frame in which its condition holds, such as a level whose player died, since it runs until the transition covers it. So its first request counts: until that change ends, a request of a later frame is dropped when the first one takes the scene off the stack, or when both push. A second `replace` of one scene is always dropped. The log says so once for each scene. The function `scene.clear` drops them all, and the promises of the preloads reject with the code `cancelled`.
- **Heavy frames.** The frame that starts the out phase, the in phase or the fade of the loading view also runs the hooks of the scenes, which may build a whole level. The time of that frame does not count for the effect, so each phase shows from its start. The tweens that start as a scene enters, or as a screen of the navigation builds, play from their start for the same reason.
- **The game pause.** Transitions, loads and loading views run on real time. So they go on at full speed while the game is paused or the time scale is zero. The top scene still updates only when its process mode runs, and a covered scene never updates.
- **Input.** By default a change holds input back from its start until the next scene entered and the effect begins to reveal it, the load included, so neither the scenes, the action map nor the focus navigation of the UI see a key, a button or a touch. A scene that fades in already hears the person, who acts on what they see. An effect that shows both scenes holds the input to its end. A key or a button that is still held when the input comes back counts as pressed again only after it is released. So the press that opened a menu never closes it. The option `blockInput = false` lets input through.
- **The background and focus loss.** A halted app lets no time pass, so a change stands still in its phase, and its loading delay and minimum time wait too. Its load goes on while the platform runs frames, since Varn's event loop still runs, promises still settle and the worker pools still decode. But an app in the background creates no GPU resources, so decoded assets wait for it to come back. Once the app runs again, the finished load settles in the next update, and the change goes on.
- **Restart and stop.** The engine removes every scene. The scene that is still loading and the preloaded scenes unload too, their tasks are cancelled, and the pending asset callbacks are dropped. So a hot reload in the middle of a load leaves nothing behind.

Everything that a scene creates with itself as the owner belongs to it and ends when it unloads. So no timer, tween, listener, GUI or task of a scene ever runs once the scene is gone, as [subscription scopes](#subscription-scopes) explains.

```lua
local events = require('haylen.events')
local scene = require('haylen.scene')
local timer = require('haylen.timer')

local function tracked(name)
    return {
        load = function(self) print('The ' .. name .. ' loads.') timer.waitAsync(0.1):await() end,
        enter = function() print('The ' .. name .. ' enters.') end,
        exit = function() print('The ' .. name .. ' exits.') end,
        unload = function() print('The ' .. name .. ' unloads.') end,
        covered = function() print('The ' .. name .. ' is covered.') end,
        uncovered = function() print('The ' .. name .. ' is on top again.') end,
        exitTransitionStarted = function() print('The exit transition of the ' .. name .. ' started.') end,
        enterTransitionFinished = function() print('The enter transition of the ' .. name .. ' finished.') end,
    }
end

for _, name in ipairs({'transitionOutStarted', 'transitionOutFinished', 'transitionInStarted', 'transitionInFinished'}) do
    events.on(name, function(transfer) print('The event ' .. name .. ' fired.') end)
end

scene.push(tracked('map'))
scene.push(tracked('inventory'), {duration = 0.4, color = '#FF000000'})
scene.pop({duration = 0.2})
```

### The world of a scene

Every scene owns a world of nodes, a `nodes::World`, from the start of its load until it unloads. The world holds the 2D tree and the 3D tree of the scene and the subsystems that work on them: its 2D and 3D physics worlds, its render world of 3D and the listener components that place the audio listener. Each one is made the first time the scene asks for it, and the trees take the physics world and the render world of their world by themselves, so a body or a mesh of a node needs no code that joins them.

- **The load.** The engine makes the world when the load of the scene starts, so the `load` hook already builds its nodes, its bodies and its meshes. A scene that loads again gets a new world.
- **Covered.** While another scene covers the scene, its world pauses, and the components of its trees do not run. The world goes on when the scene comes back to the top.
- **The unload.** The engine destroys the world right after the `unload` hook, with its trees, their nodes and every subsystem in it. So nothing of a scene that is gone keeps simulating or drawing.

Lua reads the world with [`scene.world(self)`](../lua-api/scene.md#sceneworldscene) and C++ with `Scene::getWorld()`. A space of its own next to the world of the scene, such as the preview of an item that turns in a menu, comes from [`nodes.newWorld`](../lua-api/nodes.md#nodesnewworldoptions), which takes an owner that destroys it when it ends. A world without an owner lives until `world:destroy()` runs or the app stops.

```lua
local graphics3d = require('haylen.graphics3d')
local m = require('haylen.math')
local nodes3d = require('haylen.nodes3d')
local physics3d = require('haylen.physics3d')
local scene = require('haylen.scene')

scene.push({
    load = function(self)
        local world = scene.world(self)
        self.physics = physics3d.world(world)
        local crate = nodes3d.tree(world):add({name = 'crate', position = m.vec3(0, 3, 0)})
        crate:addComponent('body3d', {size = m.vec3(1, 1, 1)})
        graphics3d.setMesh(crate:addComponent('mesh3d'), graphics3d.newMesh(graphics3d.primitives.box()), {graphics3d.newMaterial()})
    end,
    fixedUpdate = function(self, seconds)
        self.physics:step(seconds)
    end,
})
```

## Pause and process modes

The function `haylen.setPaused(true)` pauses the game, and `haylen.paused()` reads whether it is paused. The pause belongs to the game and has nothing to do with the app states:

- A halted app stops everything.
- A paused game stops only what the pause should stop, and keeps running what should run while paused, such as a pause menu.

Changing the pause publishes `paused` or `unpaused`. Fixed steps do not pile up while the game is paused.

Scenes, autoloads, timers, tweens and sounds each have a process mode. The mode decides whether they run in the current pause state. Sounds take the mode of their audio bus unless they have their own. The buses start with effects and ambience pausable, while music and interface sounds keep playing, as the [audio guide](../audio/audio.md#pause-and-process-modes) explains.

| Mode | Runs while the game plays | Runs while the game is paused |
| --- | --- | --- |
| `'inherit'` | Like its parent. | Like its parent. |
| `'pausable'` | Yes | No |
| `'whenPaused'` | No | Yes |
| `'always'` | Yes | Yes |
| `'disabled'` | No | No |

The mode `'inherit'` is the default, and what "the parent" is depends on the thing:

- A scene inherits the mode of the scene below it on the stack, and resolves to `'pausable'` at the bottom. So a settings screen pushed over a pause menu runs while the game is paused, like the menu.
- A timer or a tween with an owner inherits the mode of its owner: the resolved mode of a scene, or the `processMode` field of any other table, such as an autoload. It reads that mode again every frame. So changing the `processMode` of the owner, or of a scene below it, changes what its timers and tweens do at once.
- A timer or a tween without an owner counts as `'pausable'`.

The mode decides whether the top scene and each autoload get `update` and `fixedUpdate` and whether the input listeners they own hear input. Scenes and autoloads keep drawing in every mode, so a paused level stays on the screen under its menu. Other events, such as focus changes, reach them in every mode.

When the pause changes, every scene on the stack whose mode stops or starts it hears about it, from the bottom of the stack up. A scene gets `paused` when the change stops it, and `unpaused` when the change lets it run again. So a scene in `'whenPaused'` gets `unpaused` when the game pauses, and scenes in `'always'` or `'disabled'` hear nothing.

Timers and tweens also choose their clock. By default they count scaled time, which `haylen.setTimeScale` slows down or freezes. With `unscaled = true` a timer counts real time, and so does a tween with `timeSource = 'unscaled'`. The pause and the time scale are separate: a time scale of zero freezes scaled time but keeps calling updates with a `dt` of zero, while the pause stops what it pauses. GUIs of [`haylen.ui`](../lua-api/ui.md) keep real time, so menus animate and answer input while the game is paused.

```lua
local haylen = require('haylen')
local scene = require('haylen.scene')
local timer = require('haylen.timer')
local tween = require('haylen.tween')

local level = {
    enemies = 0,
    paused = function(self) print('The level stopped.') end,
    unpaused = function(self) print('The level runs again.') end,
}
timer.every(0.5, function() level.enemies = level.enemies + 1 end, {owner = level})

local menu = {
    processMode = 'whenPaused',
    transparent = true,
    glow = {alpha = 0},
    enter = function(self)
        haylen.setPaused(true)
        -- The owner makes the tween run while paused, like the menu.
        tween.to(self.glow, 0.5, {alpha = 1}, {owner = self, repeatCount = -1, loopMode = 'pingPong'})
        timer.after(1, function() scene.pop() end, {owner = self})
    end,
    exit = function(self)
        haylen.setPaused(false)
    end,
    unpaused = function(self) print('The menu runs.') end,
}

scene.push(level)
timer.after(1, function()
    print('Enemies before the pause: ' .. level.enemies .. '.')
    scene.push(menu)
end)
-- This timer counts through the pause, while the timer of the level stood still as long as the menu was open.
timer.after(2.6, function() print('Enemies after the pause: ' .. level.enemies .. '.') end, {processMode = 'always'})
```

## Autoloads

Autoloads are Lua modules that load before the first scene and live for the whole app. They hold what every scene shares, such as the profile of the player, the music or the connection to a server. An autoload is the table that its module returns. It receives these hooks when it defines them, with the table as `self`, and hears the input of the player through [`input.on`](../lua-api/input.md#inputontype-fn-options) with itself as the owner, while its process mode runs.

| Hook | When it runs |
| --- | --- |
| `start` | Once, right after the module loads. |
| `fixedUpdate` | For every fixed step, after the top scene, when its process mode runs. |
| `update` | Once per frame, before the scenes update, when its process mode runs. |
| `lateUpdate` | Once per frame, after the top scene got `lateUpdate`, when its process mode runs. |
| `render`, `ui` | Every frame, after the scenes of the same pass. |
| `overlay` | Once in each frame that draws, above every view and its transition, under the update screen, the hold of a launched app and the debug tools. It skips the frames of an app that shows the error screen. |
| `stop` | When the app stops, after the scenes left, from the last autoload to the first. Every autoload stops even when an earlier one fails, and the first failure shows afterwards. |

How autoloads are added and named:

- The list `autoloads` of the `lua` section of `haylen.json` names the modules, which load in its order before `source/main.lua` runs, after the [plugin files](../platform/plugins.md#the-plugin-file) of the plugins of the app started.
- The function `haylen.autoload(module)` adds one later, and `haylen.autoload(name, module)` gives it a name of its own.
- The name defaults to the last part of the module in camel case, so `state.player-data` becomes `playerData`. Then `haylen.autoloads.playerData` holds the table, which `require('state.player-data')` returns too.
- The `processMode` field of the table sets its process mode. Without one, an autoload counts as `'pausable'`.
- Starting and stopping an autoload publishes `autoloadStarted` and `autoloadStopped` with its name.

In a release, the autoloads load after the content that the app needs to start is on the device. They are Lua bytecode of the build of the app, which never downloads, as the [loading guide](../content/loading.md#autoloads) describes.

```json
{
    "name": "Haylen Island",
    "identifier": "com.haylen.app.island",
    "lua": {"autoloads": ["state.player-data"]}
}
```

```lua
-- The file `source/state/player-data.lua`.
local storage = require('haylen.storage')

local playerData = {coins = 0, playTime = 0}

function playerData:start()
    if storage.exists('profile.json') then
        self.coins = storage.readJson('profile.json').coins
    end
end

function playerData:update(dt)
    self.playTime = self.playTime + dt
end

function playerData:stop()
    storage.writeJson('profile.json', {coins = self.coins})
end

return playerData
```

```lua
-- The file `source/state/music.lua`.
return {
    processMode = 'always',
    start = function(self) print('The music starts.') end,
}
```

```lua
-- The file `source/state/clock.lua`, which shows the play time above every scene and every transition.
local graphics2d = require('haylen.graphics2d')

local clock = {seconds = 0}

function clock:update(dt)
    self.seconds = self.seconds + dt
end

function clock:overlay()
    graphics2d.beginScreen()
    graphics2d.drawText(nil, string.format('Time %d s', math.floor(self.seconds)), 24, 24)
end

return clock
```

```lua
local haylen = require('haylen')

local playerData = haylen.autoloads.playerData
playerData.coins = playerData.coins + 5
print(playerData.coins, require('state.player-data') == playerData)

local music = haylen.autoload('state.music')
print(haylen.autoloads.music == music)
```

## Subscription scopes

A listener, a timer or a tween that outlives the thing it belongs to keeps running code for something that is gone. Owners prevent that. Every function that registers something takes an `owner` option, a table or a userdata, and ends what it registered when the owner ends. These functions take an owner: `events.on`, `signal:connect`, `net.connectWebSocket`, `socket:on`, `timer.after`, `timer.every`, every tween of `haylen.tween`, `jobs.spawn`, `haylen.spawn`, `ui.mount`, `ui.on`, `debug.addMonitor`, `world:on` of `haylen.physics3d`, and the progress function of `assets.preloadAsync`.

The function `haylen.spawn(fn, {owner})` runs a task that the owner holds. The task stops for good with its owner, so it never resumes, even when a promise it waits for settles later.

| Owner | Ends |
| --- | --- |
| A scene table | When the scene unloads. |
| A GUI | When it closes. |
| Any other table or userdata, such as an autoload or a game object | When the garbage collector frees it. What it held ends at the end of that frame. |

The owner holds the functions of its listeners, and the event bus does not hold the owner. So a function may refer to its owner without keeping it alive.

A scene passes itself as the owner, such as `events.on(name, fn, {owner = self})`. A timer or a tween that inherits its process mode follows the mode of its owner too.

Without an `owner`, these functions take a default owner. In development, the default is the module whose top level is running, so a [reload](lua.md#hot-reload) of the module ends what it registered. Anywhere else, what they register belongs to the scripts of the app, so it lasts until the app removes it or stops. Once the scripts end, after the last autoload stopped, a function that registers something raises `The app is stopping, so its scripts register no listener, timer, task or any other thing with an owner anymore.`, such as in a to-be-closed variable of a task that the stop cancels.

```lua
local events = require('haylen.events')
local haylen = require('haylen')
local scene = require('haylen.scene')
local signal = require('haylen.signal')
local timer = require('haylen.timer')

local healthChanged = signal.newSignal('healthChanged')

local Arena = haylen.class('Arena')

function Arena:enter()
    healthChanged:connect(function(health) print('The health is ' .. health .. '.') end, {owner = self})
    events.on('waveStarted', function(wave) print('Wave ' .. wave .. ' started.') end, {owner = self})
    timer.every(0.25, function() print('The arena ticks.') end, {owner = self, count = 2})
end

scene.push(Arena())
timer.after(0.1, function()
    healthChanged:emit(80)
    events.emit('waveStarted', 1)
end)

timer.after(1, function()
    scene.pop()
    timer.after(0.1, function()
        -- The arena unloaded, so nothing it registered runs anymore.
        healthChanged:emit(40)
        events.emit('waveStarted', 2)
        print('Listeners left: ' .. healthChanged.size .. '.')
    end)
end)
```

## From C++

C++ code sees the same lifecycle through the engine.

| C++ | What it does |
| --- | --- |
| `Engine::getAppState()` and the events `Engine::AppActive`, `AppInactive` and `AppBackground` | Follow the app states. |
| `Scene::getWorld()` and `nodes::NodesPlugin::createWorld()` | Return the world of a scene and make a world for a space beside it. |
| `Engine::isAppCovered()` | Tells whether native UI covers the app. |
| `Engine::getScreens()` | Opens the screens of plugins. |
| `Engine::getReservedInsets()` | Returns the edges that native views reserve, in framebuffer pixels. |
| `Engine::setPaused`, `Engine::isPaused` and the events `Engine::Paused` and `Unpaused` | Control the pause. |
| `Engine::setLifecycle` | Changes the lifecycle options. |
| `Audio::setBackground`, `Engine::isBackgroundAudio` | Turn the sound that plays in the background off and on within what the app declared to the system, as `audio.setBackground` does, and keep the output in step at once. |
| The event `Engine::AppLowMemory` | Follows the memory warnings with their `platform::Event::MemoryLevel`. |
| `platform::System::getPowerSaving()`, `getThermalState()`, `getTimeZone()` | The power saving mode, the thermal state and the time zone, as `haylen.system` reads them. |
| `TimerScheduler::after`, `every` and their `Options` | Start a timer with a process mode, `unscaled` and an `owner`, and return the `core::Connection` that cancels it and that pauses it while it is blocked. The built-in plugin `haylen.timers` owns the scheduler, which C++ finds with `engine.getService<haylen::core::TimerScheduler>()`, and plugins of every language start timers through the service `haylen.timers.Timers` of the [contract](../reference/contract.md). |
| `setProcessMode`, `setTimeSource` and `setOwner` of a tween | Give a tween its process mode, its time source, `Tween::TimeSource::Scaled`, `Unscaled` or `FixedStep`, and the owner whose end cancels it. |
| `TweenManager`, `EasingRegistry`, `InterpolatorRegistry` and `MotionRegistry` | Play the tweens of the app and hold the easing curves, interpolators and motions that apps and plugins add by name. The built-in plugin `haylen.tweens` owns them, which C++ finds with `engine.getService<haylen::core::TweenManager>()` and its siblings, and plugins of every language play tweens and add curves, interpolators and motions through the services `haylen.tweens.Tweens`, `haylen.tweens.Easings`, `haylen.tweens.Interpolators` and `haylen.tweens.Motions` of the [contract](../reference/contract.md). |
| `PropertyTrack` | Animates a native value of a target that the `Lifetime` of the target names, so a tween stops before it writes into a target that ended. |
| `Engine::getEvents()` | The event bus, whose engine events are the registered types that the [events reference](types.md#the-bus-from-c) lists, such as `Engine::AppBackground`. |
| `core::Lifetime` and `core::LifetimeSource` | The owner of what C++ registers, which ends with the object that keeps the source. |
| `core::ConnectionScope` | A member that ends every connection it holds when its owner is destroyed. |

An object that registers listeners in C++ keeps a `core::LifetimeSource` as a member and passes its `Lifetime` as the `owner` of each registration. It passes the same `Lifetime` to every call that answers later, such as `Engine::captureScreen`, `ContentManager::acquire` or `System::readClipboard`, which takes it as the last argument or in its options. The lifetime ends when the source ends or is destroyed, and from then on a signal, the event bus, the bridge, the timers and the tweens drop what the owner registered the next time it would run, and the UI plugin unmounts the GUIs that `Ui::mount` mounted for it at its next update, so nothing runs for an owner that is gone. A `Scene::getLifetime()` ends when the scene unloads, and a scene that loads again gives a new one. A `Lifetime` made without a source belongs to no owner and never ends. Copying a lifetime allocates nothing, and any thread may read it. A Lua owner has a lifetime too, which ends when the owner is released or collected, so the native parts of a binding take it as their owner.

A registry that holds one entry for each name, such as the easing curves or the asset types, refuses a name that an entry already holds. An owner whose place other code is about to take gives its names up with `LifetimeSource::setRetiring(true)`, which `Lifetime::isRetiring` tells. From then on another entry may take each of its names and answers in its place. When the retiring owner ends, its entries leave. When the new entry leaves first, the one before it answers again. A hot reload marks the owners of the modules that it runs again this way, so a module adds its things under the same names on every load, and a load that fails changes none of them.

Something that must act the moment an owner ends, rather than the next time it would run, hears the end with `Lifetime::onEnd`, such as an asset load that fails as soon as its cancellation ends. The action runs once, on the thread that ends the lifetime, after the actions added before it, and outside any lock, so it may add actions or end other owners. It returns a `core::Connection` that removes the action before the end at once, so an owner that lives long keeps nothing of the registrations that ended before it, and that skips the action while it is blocked. An action added to a lifetime that already ended runs at once on the calling thread, and a lifetime without an owner never runs one. The list of actions is made only on the first `onEnd`, so a lifetime that nothing waits for allocates nothing. The owners of the plugin contract that the service `haylen.core.Lifetimes` makes end through the same actions: an owner made under another ends through an action of that owner, and a plugin of any language adds an action with `Lifetimes.addEndAction`, whose handle `Lifetimes.removeEndAction` takes back, so an owner that lives long keeps nothing of the registrations that left before it. An action must not let an exception escape, since the end of a lifetime cannot fail, and an action that runs on another thread posts its work to the frame thread with `JobSystem::postToFrame`.

```cpp
#include <functional>
#include <utility>

#include "haylen/core/Connection.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/Lifetime.hpp"

class Transfer final {
  public:
    Transfer(haylen::core::JobSystem& jobs, const haylen::core::Lifetime& cancellation, std::function<void()> stop) {
        ending = cancellation.onEnd([&jobs, stop = std::move(stop)] { jobs.postToFrame(stop); });
    }

    ~Transfer() {
        ending.disconnect();
    }

  private:
    haylen::core::Connection ending;
};
```

What finishes once takes an owner the same way and never calls back after it ended: the asynchronous loads and reads of `assets::Manager`, `loadAsync`, `decodeAsync`, `bytesAsync`, `readAsync` and `acquireAsync`, the reads and the captures of `graphics::Device`, the completions of the scene changes and preloads of `SceneManager`, and the tasks and completions of `JobSystem`. `Lifetime::guard` wraps any other callback so that it runs only while the lifetime lasts. The registries that return a `core::Connection` take an owner as well, and an entry whose owner ended reads as absent and leaves the next time its registry uses it: the sources of packs of `ContentManager::addPackSource`, the commands of `debug::Console::addCommand`, the handlers of `platform::Bridge::addHandler`, the drawers and monitors of `DebugPlugin` and the text effects and icons of `text::RichTextRegistry::addEffect` and `addIcon`.

```cpp
#include "haylen/core/Engine.hpp"
#include "haylen/core/EventBus.hpp"
#include "haylen/core/LifetimeSource.hpp"

// An event of the app, which it registers with "engine.getTypes().add<CoinCollected>()" before anything uses it.
struct CoinCollected {
    int value = 1;

    static void describe(haylen::core::TypeBuilder<CoinCollected>& type) {
        type.name("CoinCollected").category(haylen::core::TypeDescriptor::Category::Event).field<&CoinCollected::value>("value");
    }
};

class Hud final {
  public:
    explicit Hud(haylen::core::Engine& engine) {
        engine.getEvents().on<CoinCollected>([this](const CoinCollected& coin, haylen::core::EventBus::Event&) { coins += coin.value; }, {.owner = lifetime.getLifetime()});
    }

  private:
    int coins = 0;

    // Declared last, so it ends before the members that the listener reads.
    haylen::core::LifetimeSource lifetime;
};
```

A `core::Scene` overrides the same hooks as a Lua scene table. Its `getState` returns its state, its `getProcessMode` returns its mode, and `Scene::listen` ties a connection to the scene until it unloads.

Its `load(engine, context)` receives a `core::SceneLoad`:

- The load finishes when the hook returns, unless the hook takes a `SceneLoad::Deferral` with `context.defer()`. It then completes or fails the deferral later.
- A deferral destroyed before it completed fails the load with `The scene load was dropped before it finished.`. So a load never waits for work that was dropped. A hook that throws while it holds a deferral fails the load with its own error instead.
- `context.preload(group)` holds the load until an asset group loaded.

`SceneManager::push` and `replace` take `SceneManager::Options` with the transition, the `parameters` as a `core::Variant`, a `core::LoadingView`, the loading delay, minimum time and fade-out, `unloadBeforeLoad`, the completion, which receives a `Result` with the outcome and the error, and the `owner` of the completion, a `core::Lifetime`. The completion of an owner that ended never runs, whether the change ends on its own, fails or is dropped by a clear or the stop of the engine, and `pop`, `popTo`, `popToRoot` and `preload` take the owner after their completion. The Lua binding gives `scene.preloadAsync` the owner of its options, or the default owner. A listener that consumes `SceneManager::SceneLoadFailed` takes the failure of the change. `SceneManager::preload`, `isPreloaded` and `cancelPreload` preload scenes, and the events of the transition phases, such as `SceneManager::TransitionOutStarted`, carry the scene on top before the change in `from` and the one after it in `to`.

```cpp
#include <cstdint>
#include <memory>
#include <optional>
#include <utility>

#include "haylen/2d/graphics/SceneTransition2D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/JobSystem.hpp"
#include "haylen/core/Lifetime.hpp"
#include "haylen/core/Log.hpp"
#include "haylen/core/Result.hpp"
#include "haylen/core/Scene.hpp"
#include "haylen/core/SceneLoad.hpp"
#include "haylen/core/SceneManager.hpp"
#include "haylen/core/Variant.hpp"

// A level that builds its navigation data on a worker while the transition holds the covered screen. The worker writes into shared data, so a level that unloads before the job returns is never touched, and its deferral then changes nothing.
class Level final : public haylen::core::Scene {
  public:
    void load(haylen::core::Engine& engine, haylen::core::SceneLoad& context) override {
        context.preload("level");
        auto deferral = std::make_shared<haylen::core::SceneLoad::Deferral>(context.defer());
        engine.getJobs().run([] { return 42; }, [target = cells, deferral](const haylen::core::Result<int>& result) {
            if (result.isOk()) {
                *target = result.getValue();
            }

            deferral->complete();
        });
    }

    void enter(haylen::core::Engine&, const haylen::core::Variant& parameters) override {
        difficulty = parameters.getInteger();
    }

  private:
    std::shared_ptr<std::optional<int>> cells = std::make_shared<std::optional<int>>();
    std::int64_t difficulty = 0;
};

// Opens the level for a menu, whose lifetime owns the completion, so a menu that closed first hears nothing.
void openLevel(haylen::core::Engine& engine, const haylen::core::Lifetime& menu) {
    haylen::core::SceneManager::Options options{.transition = haylen::graphics2d::SceneTransition2D::fade(0.8F), .parameters = haylen::core::Variant::fromInteger(2)};
    options.completion = [](const haylen::core::SceneManager::Result& result) { haylen::core::Log::info("The level opened: {}.", result.outcome == haylen::scenes::Outcome::Completed); };
    options.owner = menu;
    engine.getService<haylen::core::SceneManager>().replace(std::make_shared<Level>(), std::move(options));
}
```

The built-in plugin `haylen.scenes` owns the stack, which C++ finds with `engine.getService<haylen::core::SceneManager>()`.

### Scenes from a plugin

Plugins of every language add types of scenes by name through the service `haylen.scenes.SceneTypes` of the [contract](../reference/contract.md), and change the stack through `haylen.scenes.Scenes`. The object of a type hears every hook of each scene of the type with the handle of the scene, and answers in `isTransparent` and `getProcessMode` whether the scenes below it show and when it runs in the game pause. A type writes only the hooks that it uses, at least one of `enter`, `update`, `render` and `ui`. A change names its transition effect and its easing curve, and its callback hears whether it `completed`, was `dropped` or `failed` with the sentence of the error.

- `Scenes.getOwner` gives the owner of a scene, which ends when the scene unloads, so what a plugin registers with it ends with the scene.
- `Scenes.getTree` gives the key of the tree of its 2D or 3D nodes, which [nodes from plugins](../2d/nodes.md#nodes-from-plugins) puts to use.
- `Scenes.makeScene` makes a scene of a type without showing it, which `preload` loads ahead of time and `pushScene` shows later. `Scenes.lendScene` hands out a scene again by its handle.
- `Scenes.describe` tells the name and the state of a scene, how far its load is and whether it takes the input.
- `Scenes.makeEffect` makes a transition effect by its name. A plugin that wraps or replaces the service may answer with a transition of its own, which scripts name and ease like any other.

The hook `load` never blocks the frame. It returns `false` when the scene is ready, or starts its work, such as a job or a download, and returns `true`, which keeps the load open. The plugin then tells how far the load is with `Scenes.setLoadProgress` and ends it with `Scenes.completeLoad`, or with `Scenes.failLoad` and the sentence that says why. Work that belongs to the owner of the scene ends with a scene that is dropped while it loads, so nothing ends a load that is gone.

<!-- example
struct MapTiles {
    void decode();
    void draw();
};
-->
```cpp
#include "haylen/core/ContractCallback.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/JobsClient.hpp"
#include "haylen/scenes/SceneTypeProvider.hpp"
#include "haylen/scenes/SceneTypesClient.hpp"
#include "haylen/scenes/ScenesClient.hpp"

// A map screen of the plugin "maps", which decodes its tiles on the task pool while the screen before it fades out.
class Overview final : public haylen::scenes::SceneTypeProvider {
  public:
    explicit Overview(haylen::core::Engine& engine) : jobs(engine.getClient<haylen::core::JobsClient>()), scenes(engine.getClient<haylen::scenes::ScenesClient>()) {}

    [[nodiscard]] bool load(HaylenHandle scene, const haylen::core::Variant&) override {
        using Jobs = haylen::core::JobsClient;
        const HaylenCallback work = haylen::core::ContractCallback::make<Jobs::Run>([decoded = tiles](const Jobs::Run&) { decoded->decode(); });
        const HaylenCallback completion = haylen::core::ContractCallback::make<Jobs::Completion>([this, scene](const Jobs::Completion& ended) {
            if (ended.outcome == Jobs::Outcome::Completed) {
                scenes.completeLoad(scene);
            } else {
                scenes.failLoad(scene, ended.message);
            }
        });
        static_cast<void>(jobs.schedule(work, {.pool = Jobs::Pool::Task, .owner = scenes.getOwner(scene), .completion = completion}));
        return true;
    }

    void render(HaylenHandle) override {
        tiles->draw();
    }

  private:
    haylen::core::JobsClient jobs;
    haylen::scenes::ScenesClient scenes;
    std::shared_ptr<MapTiles> tiles = std::make_shared<MapTiles>();
};

void openOverview(haylen::core::Engine& engine, Overview& overview, HaylenOwner owner) {
    engine.getClient<haylen::scenes::SceneTypesClient>().add("maps.Overview", overview.getClient(), owner);
    static_cast<void>(engine.getClient<haylen::scenes::ScenesClient>().push("maps.Overview", {.transition = "fade", .seconds = 0.5F, .ease = "quadOut", .owner = owner}));
}
```

A plugin also draws its own transitions. An object of the interface `haylen.scenes.Transition` goes into `custom` of one change, or a factory that `haylen.scenes.Effects` keeps under a name makes one for every change that names it, those of scripts included. The engine asks `getNeeds` once: the progress at which the transition covers the screen, or `0` for one that shows both scenes, the progress at which the scenes that leave exit, and a format of depth for a transition that reads how far the surfaces lie. It then calls `render` in every frame with the handles of the two images and the eased progress. A handle stays the same while its image does, so a plugin takes the texture of the image from `haylen.graphics.RenderTargets` once and draws it with any renderer. The curve is the one of `ease` for a transition in `custom` and the `easing` of the change for a named one. The optional `getPlacement` tells how each image shows, which the [native views](../ui/native-views.md#transitions-of-scenes) of its scenes follow.

```cpp
// A curtain that falls over the scene that leaves and rises over the one that comes, drawn by the plugin with a draw list of its own.
class Curtain final : public haylen::scenes::TransitionProvider {
  public:
    [[nodiscard]] haylen::scenes::TransitionClient::Needs getNeeds() override {
        return {.switchProgress = 0.5F, .exitProgress = 0.5F};
    }

    [[nodiscard]] float ease(float progress) override {
        return progress * progress * (3.0F - 2.0F * progress);
    }

    void render(const haylen::scenes::TransitionClient::Frames& frames) override {
        const bool falls = frames.progress <= 0.5F;
        drawImage(falls ? frames.outgoing : frames.incoming);
        drawVelvet(falls ? 2.0F * frames.progress : 2.0F - 2.0F * frames.progress);
    }

    // The engine lets go of the transition once the change ended.
    void release() noexcept override {
        delete this;
    }
};
```

A [loading view](#loading-preloading-and-errors) of a plugin is an object of the interface `haylen.scenes.LoadingView` in the struct `Loading` that the plugin chains to the change. It hears `enter`, `update`, `render`, `ui` and `exit` with the progress and the message of the load, and `release` once the change let go of it. Only `render` and `release` are required. The engine runs only scenes of its own, those of scripts and those of the types that plugins add, and refuses a `haylen.scenes.Scene` of another implementation with `unsupported`.

### The app from a plugin

A plugin of any language controls the app through the service `haylen.core.App` of the plugin contract, on the frame thread. The function `quit` stops the app with an exit status, `canQuit` tells whether the platform then closes it, `restart` starts it again from its package once the frame ends, `setPaused` pauses the game, `setTimeScale` slows its time down and `listArguments` writes the [launch arguments](../lua-api/haylen.md#haylenlauncharguments). The function `launch` runs another app in place of this one, as `haylen.launch` does: this app starts again once that one quits, the scripts of the launched app reach native code only when those of this app do and `withholdNativeAccess` does not keep it from them, and a launch that names no colors and no gestures of the hold that leaves the app takes those of the engine. The function `hasNativeAccess` tells whether the scripts of the app reach native code. A plugin hears the changes of the app, such as `Paused`, through `haylen.core.Events`. A plugin that shows native UI over the app never pauses the game itself, since a cover of `haylen.platform.Covers` halts and mutes the whole app, as [Covered by native UI](#covered-by-native-ui) describes.

```cpp
// A photo mode freezes the game while the person frames the picture.
void PhotoMode::open() {
    app.setTimeScale(0.0);
}

void PhotoMode::close() {
    app.setTimeScale(1.0);
}

void PhotoMode::start(core::Engine& engine) {
    app = engine.getClient<core::AppClient>();
}
```

### Signals

C++ code uses the typed `core::Signal` template, which has the same priorities, `once` listeners, owners and blocking. A slot whose option `queue` is the frame queue of the engine runs at the end of the frame, like a deferred listener. A `core::ScopedConnection`, which code makes from a connection only explicitly, disconnects its listener when it is destroyed, and a `core::ConnectionScope` disconnects every connection it holds.

```cpp
#include "haylen/core/ScopedConnection.hpp"
#include "haylen/core/Signal.hpp"

class Player final {
  public:
    haylen::core::Signal<int> healthChanged;
};

// The bar stops listening when it is destroyed, so the player never calls a bar that is gone.
class HealthBar final {
  public:
    explicit HealthBar(Player& player) : connection(player.healthChanged.connect([this](int health) { shown = health; }, {.priority = 10})) {}

  private:
    int shown = 100;
    haylen::core::ScopedConnection connection;
};
```
