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
| `inputSources` | list of tables | The sources of input of the frame, such as the controllers, the hands, the gaze or a finger on the screen, each a table with `id`, the number of the source, `device`, the id of its input device that `input.rumbleDevice` takes, absent where the app removed the input plugin, `handedness`, `'none'`, `'left'` or `'right'`, `targetRayMode`, `'gaze'`, `'trackedPointer'`, `'screen'` or `'transientPointer'`, `hand`, whether the source is a tracked hand with no controller in it, `profile`, the kind of its controller or `''`, `aim`, the location of its ray, and `grip`, the location of the hand that holds it, absent for a source that nobody holds. Each location is `{tracked, position, orientation}` in the space of the session, as the [XR guide](../xr/xr.md#sources-of-input) explains with the controls that the action map reads. |
| `layers` | list of `XrLayer` | The composition layers of the session that were not removed, in the order they were added, the lowest first. |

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

### session:addLayer(options)

Adds a composition layer over the views of the session and over its layers, and returns it as an `XrLayer`, which the [XR guide](../xr/xr.md#composition-layers) explains. Every option is optional.

| Option | Default | Meaning |
| --- | --- | --- |
| `kind` | `'quad'` | `'quad'`, `'cylinder'`, `'equirect'` or `'cube'`. |
| `layout` | `'mono'` | `'mono'`, where both eyes see the whole image, or `'stereoLeftRight'`, where the left eye sees its left half and the right eye its right half. A cube takes `'mono'`. |
| `space` | The space of the session | The space that the pose is in, such as `'viewer'` for a layer that follows the head. |
| `position` | `Vec3(0, 0, 0)` | The place of the layer in its space in meters, which a cube does not take. |
| `orientation` | The identity | The turn of the layer, a `Quat`. |
| `width`, `height` | `1`, `1` | The size of a quad in meters. |
| `radius` | `2` for a cylinder, `0` otherwise | The radius of a cylinder or an equirect in meters, where `0` lays an equirect infinitely far. |
| `centralAngle` | `math.pi / 4` | The angle in radians that a cylinder spans around its axis. |
| `aspectRatio` | `2` | The width of the arc of a cylinder over its height. |
| `centralHorizontalAngle` | `2 * math.pi` | The angle in radians that an equirect spans around its vertical axis. |
| `upperVerticalAngle`, `lowerVerticalAngle` | `math.pi / 2`, `-math.pi / 2` | The angles in radians of the top and the bottom of an equirect from the horizon. |
| `pixelWidth`, `pixelHeight` | `1024`, `1024` | The pixels of the image, both halves of a stereo layout together, or of each square face of a cube. |
| `owner` | The default owner | The owner whose end removes the layer. |

```lua
local video = session:addLayer({kind = 'equirect', layout = 'stereoLeftRight', pixelWidth = 3840, pixelHeight = 1920, owner = self})
```

### session:close()

Asks the runtime to end the session, which reports `stopping` and then `ended`.

## XrLayer

A composition layer that `session:addLayer` added. Its place and the sizes of its shape are settable and take effect in the next frame, and the other properties are read-only.

| Property | Type | Meaning |
| --- | --- | --- |
| `kind` | string | `'quad'`, `'cylinder'`, `'equirect'` or `'cube'`. |
| `layout` | string | `'mono'` or `'stereoLeftRight'`. |
| `space` | string | The space that its pose is in. |
| `composed` | boolean | `true` when the runtime composes the layer, and `false` when `graphics3d.renderSession` draws it into the views. |
| `removed` | boolean | `true` once the app removed it, its owner ended or its session ended. |
| `target` | `RenderTarget` or nil | The image that the app draws the layer into in this frame, nil in a frame that the person does not see of a composed layer and once the layer was removed. A cube raises its sentence, since it has six faces. |
| `position`, `orientation` | `Vec3`, `Quat` | The pose of the layer in its space. |
| `width`, `height`, `radius`, `centralAngle`, `aspectRatio`, `centralHorizontalAngle`, `upperVerticalAngle`, `lowerVerticalAngle` | number | The sizes and angles of its shape, as the options of `session:addLayer` name them. |

### layer:faceTarget(face)

Returns the image of a face of a cube in this frame, from `1` to `6` in the order positive x, negative x, positive y, negative y, positive z and negative z, or nil as `target` is. A layer that is no cube raises its sentence.

```lua
for face = 1, 6 do
    graphics.beginCapture(sky:faceTarget(face))
    canvas:drawImage(faces[face], 0, 0)
    graphics.endCapture()
end
```

### layer:remove()

Removes the layer, which shows no more from the next frame on. Removing it again changes nothing.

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
| `The session of XR ended, so it takes no layer.` | The method `session:addLayer` ran on an ended session. |
| `An XR session holds at most 16 layers. Remove a layer before adding another.` | The method `session:addLayer` ran on a session with 16 layers. |
| `A quad layer needs a width and a height above 0 meters.` | A quad layer took a size of 0 or less. |
| `A cylinder layer needs a radius above 0 meters, a central angle above 0 and at most a turn and an aspect ratio above 0.` | A cylinder layer took a shape that cannot show. |
| `An equirect layer needs a radius of 0 or more meters and a central horizontal angle above 0 and at most a turn.` | An equirect layer took a shape that cannot show. |
| `An equirect layer needs a lower vertical angle below its upper one, both from straight down to straight up.` | The vertical angles of an equirect layer cross or pass a pole. |
| `A cube layer takes the layout "mono" and square faces.` | A cube layer took a stereo layout or faces that are not square. |
| `The image of an XR layer of the layout "stereoLeftRight" needs an even width, half for each eye.` | A stereo layer took an odd width. |
| `The image of an XR layer needs at least one pixel on each side.` | A layer took a pixel size of 0. |
| `The pose of an XR layer needs a finite position and a normalized orientation.` | A layer took a position that is not finite or an orientation that is not normalized. |
| `An XR layer keeps its kind, its layout, its space and the size of its image. Add another layer to change them.` | A setter of a layer tried to change what the layer keeps. |
| `The XR layer was removed, so it takes no shape.` | A property of a removed layer was set. |
| `A cube layer has an image for each of its six faces. Draw them through "faceTarget".` | The property `target` was read on a cube layer. |
| `Only a cube layer has faces. Draw the other layers through "target".` | The method `layer:faceTarget` ran on a layer that is no cube. |
