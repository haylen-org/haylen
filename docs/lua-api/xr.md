# 📖 `haylen.xr`

The module `haylen.xr` opens the sessions of XR of the app: a view inside the window, a headset or the world seen through the camera of a phone. It tells whether the runtimes of the engine, the platform and plugins run a mode, opens a session on the first runtime that grants it and reads the state, the views and the spaces of each session. The [XR guide](../xr/xr.md) explains the runtimes, the modes, the spaces and the states.

```lua
local xr = require('haylen.xr')
```

## Functions

| Function | Returns | Section |
| --- | --- | --- |
| `xr.sessionSupportAsync(mode, options)` | promise of `{state, message}` | [Support](#xrsessionsupportasyncmode-options) |
| `xr.requestSessionAsync(options)` | promise of `XrSession` | [Sessions](#xrrequestsessionasyncoptions) |
| `xr.sessions()` | list of `XrSession` | [Sessions](#xrsessions) |

### xr.sessionSupportAsync(mode, options)

Asks the runtimes whether they run sessions of the mode, `'inline'`, `'immersiveVr'` or `'immersiveAr'`, and returns a Varn promise that resolves with `{state, message}`. The `state` is `'granted'`, `'prompt'` where the runtime asks the person when the app opens the session, `'denied'` when the person or the system refused the mode to the app, or `'unsupported'` when no runtime runs it, and `message` says why for every answer but `'granted'`. An app shows the button that enters a mode only when the answer is `'granted'` or `'prompt'`.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `owner` | table or userdata | the [default owner](events.md#owners) | Gives the call up when the owner ends first. The promise then rejects with the code `cancelled`, which never stops the app. |
| `cancel` | `Cancellation` | none | Gives the call up when [`haylen.newCancellation`](haylen.md#haylennewcancellation) cancels it first, as the owner does. |

```lua
local async = require('async')
local xr = require('haylen.xr')

async.spawn(function()
    local support = xr.sessionSupportAsync('immersiveVr'):await()
    print('Immersive sessions: ' .. support.state)
end)
```

### xr.requestSessionAsync(options)

Opens a session on the first runtime that grants its mode and returns a Varn promise that resolves with the `XrSession` once the system made it, in the state `ready` or later. A runtime that the person or the system refused rejects with the code `'denied'`, a mode or a required feature that no runtime has rejects with `'unsupported'`, and a runtime that failed rejects with `'failed'`, each with the sentence of the runtime. Asking for an immersive session while another immersive session is open raises an error, since the person sees one immersive world at a time.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `mode` | string | `'inline'` | `'inline'`, `'immersiveVr'` or `'immersiveAr'`. |
| `space` | string | `'viewer'` for `inline`, `'local'` otherwise | The space that the poses of the views are in: `'viewer'`, `'local'`, `'localFloor'`, `'stage'` or `'unbounded'`. |
| `required` | list of strings | none | The features of the runtime that the session needs, by the names of the runtime. A runtime without one of them refuses the session. |
| `optional` | list of strings | none | The features that the session uses where the runtime has them. |
| `owner` | table or userdata | the [default owner](events.md#owners) | The owner of the session, which ends the session when it ends, and gives the call up when it ends first. |
| `cancel` | `Cancellation` | none | Gives the call up when it is cancelled first. A session that arrives after that closes at once. |

```lua
local async = require('async')
local xr = require('haylen.xr')

async.spawn(function()
    local session, message, failure = xr.requestSessionAsync({mode = 'immersiveVr', space = 'localFloor', owner = self}):await()
    if failure then
        print('No headset session: ' .. failure.code, message)
        return
    end

    print('The session runs on ' .. session.runtime .. '.')
end)
```

### xr.sessions()

Returns the sessions of the app that have not ended, in the order the app asked for them.

## XrSession

A session of XR. Its properties are read-only, besides `foveation`.

| Property | Type | Meaning |
| --- | --- | --- |
| `mode` | string | The mode of the session. |
| `space` | string | The space that the poses of its views are in. |
| `state` | string | `'idle'`, `'ready'`, `'running'`, `'visible'`, `'focused'`, `'stopping'`, `'lost'` or `'ended'`, as the [XR guide](../xr/xr.md#states) explains. |
| `runtime` | string | The name of the runtime that runs it, such as `'inline'`. |
| `running` | boolean | `true` while the runtime paces its frames, in the states `running`, `visible` and `focused`. |
| `shown` | boolean | `true` when the person sees the frame that the app updates. |
| `displayTime` | number | The seconds on the clock of the runtime when the frame that the app updates shows, `0` before the first frame. |
| `views` | list | The views of the frame that the app updates, each `{position, orientation, fov, width, height, scale}`, with `position` a `Vec3` in meters, `orientation` a `Quat`, `fov` the table `{left, right, top, bottom}` of angles in radians from the direction the view looks along, and the size in pixels. The list is empty while the session does not run. |
| `frameRate` | number | The frame rate of the session, or `0` where the runtime does not tell it. |
| `frameRates` | list of numbers | The frame rates that the runtime offers, empty where it picks the rate itself. |
| `foveation` | number | How much the edges of the views lose of their resolution, from `0` for none to `1` for the most that the runtime offers. Setting it raises the sentence of a runtime without foveation, such as `inline`. |

The function [`graphics3d.renderSession`](graphics3d.md#graphics3drendersessionworld-session-camera-options) draws a world through the views of the session into the images that its runtime shows.

### session:locate(space)

Returns `{tracked, position, orientation}`, where the space is in the space of the session at the moment that the frame shows. A runtime without the space raises its sentence, and so does a session that does not run.

```lua
local floor = session:locate('localFloor')
if floor.tracked then
    print('The floor is ' .. -floor.position.y .. ' meters below.')
end
```

### session:requestFrameRate(rate)

Asks the runtime for one of the rates of `frameRates`. A rate that the runtime does not offer raises its sentence.

### session:requestViewScale(scale)

Asks the runtime to draw the views of the next frames at a share of their recommended size, above `0` and at most `1`, which the `scale` of each view tells once the runtime took it. An app that misses frames lowers it, so the GPU draws fewer pixels. A runtime that keeps the size of its views raises its sentence.

```lua
if session:stats().missedFrames > 10 then
    session:requestViewScale(0.8)
end
```

### session:stats()

Returns `{frames, missedFrames, frameSeconds}`: the frames that the session began, the periods of its frame rate in which the runtime showed no new frame of the app, and the seconds between the last two frames that it showed. The runtime shows the frame before again in a period that the app misses, so a count that grows means the app takes too long for the frame rate.

### session:close()

Asks the runtime to end the session, which reports `stopping` and then `ended`.

## Events

The sessions publish this event on [`haylen.events`](events.md#engine-events).

| Event | When | Data |
| --- | --- | --- |
| `xrSessionStateChanged` | A session took another state. | `{state, mode}` |

## Errors

| Message | Cause |
| --- | --- |
| `An immersive session of XR is open already. Close it before you ask for another one.` | The function `xr.requestSessionAsync` asked for an immersive session while one is open. |
| `The session of XR does not run, so it locates no space. Locate spaces while its state is "running", "visible" or "focused".` | The method `session:locate` ran on a session that does not run. |
| `The session of XR ended, so it takes no frame rate.` | The method `session:requestFrameRate` ran on an ended session. |
| `The session of XR ended, so it takes no scale of its views.` | The method `session:requestViewScale` ran on an ended session. |
| `The session of XR ended, so it takes no foveation.` | The property `foveation` was set on an ended session. |
