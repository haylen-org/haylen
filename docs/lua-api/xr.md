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
| `xr.newRig(options)` | `XrRig` | [XrRig](#xrnewrigoptions) |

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

A session of XR. Its properties are read-only, besides `foveation` and `blendMode`.

| Property | Type | Meaning |
| --- | --- | --- |
| `mode` | string | The mode of the session. |
| `space` | string | The space that the poses of its views are in. |
| `state` | string | `'idle'`, `'ready'`, `'running'`, `'visible'`, `'focused'`, `'stopping'`, `'lost'` or `'ended'`, as the [XR guide](../xr/xr.md#states) explains. |
| `runtime` | string | The name of the runtime that runs it, such as `'inline'`. |
| `running` | boolean | `true` while the runtime paces its frames, in the states `running`, `visible` and `focused`. |
| `shown` | boolean | `true` when the person sees the frame that the app updates. |
| `displayTime` | number | The seconds on the clock of the runtime when the frame that the app updates shows, `0` before the first frame and while the session does not run. |
| `views` | list | The views of the frame that the app updates, each `{position, orientation, fov, width, height, scale}`, with `position` a `Vec3` in meters, `orientation` a `Quat`, `fov` the table `{left, right, top, bottom}` of angles in radians from the direction the view looks along, and the size in pixels. The list is empty while the session does not run. |
| `frameRate` | number | The frame rate of the session, or `0` where the runtime does not tell it. |
| `frameRates` | list of numbers | The frame rates that the runtime offers, empty where it picks the rate itself. |
| `foveation` | number | How much the edges of the views lose of their resolution, from `0` for none to `1` for the most that the runtime offers. Setting it raises the sentence of a runtime without foveation, such as `inline`. |
| `inputSources` | list of tables | The sources of input of the frame, such as the controllers, the hands, the gaze or a finger on the screen, each a table with `id`, the number of the source, `device`, the id of its input device that `input.rumbleDevice` takes, absent where the app removed the input plugin, `handedness`, `'none'`, `'left'` or `'right'`, `targetRayMode`, `'gaze'`, `'trackedPointer'`, `'screen'` or `'transientPointer'`, `hand`, whether the source is a tracked hand with no controller in it, `profile`, the kind of its controller or `''`, `aim`, the location of its ray, and `grip`, the location of the hand that holds it, absent for a source that nobody holds. Each location is `{tracked, position, orientation}` in the space of the session, as the [guide of the input of XR](../xr/input.md#sources-of-input) explains with the controls that the action map reads. |
| `models` | list of tables | The models of the controllers that the runtime draws in the frame, empty before `session:requestModels` and on a runtime without models of its own, each a table with `id`, the number of the model, `handedness`, the hand of its controller, `location`, where its root is, `{tracked, position, orientation}` in the space of the session, and `nodes`, its nodes that move, each `{name, visible, position, orientation}` with the name of the node in its file and its place and turn in the space of its parent node. The controllers of `graphics3d.newXrControllers` draw them by themselves. |
| `features` | list of strings | The features that the runtime enabled for the session, in the camelCase names of the engine, such as `'handTracking'` or `'anchors'`, from those that the app and the extensions of XR asked for. |
| `blendModes` | list of strings | The ways that the device mixes the views with the world behind them, `'opaque'` for a headset that shows only the views, `'additive'` for glasses that add their light to the world and `'alphaBlend'` for a device that shows the world through its cameras where the views are transparent. |
| `blendMode` | string | The blend mode of the frames, one of `blendModes`. Setting it to another mode raises the sentence of a runtime that keeps its mode, such as WebXR. |
| `hands` | list of tables | The left hand and then the right hand, each `{handedness, tracked, pinch, aim, joints}`: `pinch` from `0` to `1` as the thumb and the index finger meet, `aim` the location of the ray it aims with, and `joints` the 26 joints of the hand skeleton of XR by name, from `palm` and `wrist` to `littleTip`, each `{tracked, position, orientation, radius}` in meters. A hand that no runtime or extension tracks has `tracked` false, as the [guide of the input of XR](../xr/input.md#hands-planes-meshes-and-anchors) explains. |
| `body` | table | The body of the person, `{tracked, joints}`, whose `joints` hold the 22 joints of the humanoid profile by name, `hips`, `spine`, `chest`, `upperChest`, `neck`, `head`, and `Shoulder`, `UpperArm`, `LowerArm`, `Hand`, `UpperLeg`, `LowerLeg`, `Foot` and `Toes` after `left` and `right`, such as `leftUpperArm`, each `{tracked, position, orientation, confidence}`. The `orientation` is the turn of the joint from the pose of a T, and the `confidence` runs from `0` for a guess to `1`. A body that no runtime or extension tracks has `tracked` false, as the [guide of the input of XR](../xr/input.md#the-body-and-the-face) explains. |
| `face` | table | The face of the person, `{tracked, location, upperConfidence, lowerConfidence, expressions}`, whose `expressions` hold the weight of each of the names of [`animation3d.faceExpressions`](animation3d.md#animation3dfaceexpressions) from `0` to `1`, `location` where the head is, `{tracked, position, orientation}`, and the two confidences how sure the runtime is of the eyes, the brows and the nose, and of the rest of the face. A face that no runtime or extension tracks has `tracked` false. |
| `planes` | list of tables | The flat surfaces of the world that the runtime and the extensions track, each `{id, position, orientation, alignment, label, polygon}`, whose `alignment` is `'horizontal'`, `'vertical'` or `'arbitrary'`, `label` what it is, such as `'floor'`, or `''`, and `polygon` the outline as a list of `Vec2` in the `x` and `z` of its pose, whose `y` axis is its normal. |
| `sceneMeshes` | list of tables | The meshes of the surfaces of the world, each `{id, revision, position, orientation, label, positions, indices}`, whose `positions` hold three numbers for each vertex and whose `indices` count the vertices from 1, three for each triangle, as [`graphics3d.newMesh`](graphics3d.md) takes them. The `revision` grows whenever the mesh changes. |
| `anchors` | list of `XrAnchor` | The anchors of the session, those that the app added and those that the runtime and the extensions publish. |
| `hitTests` | list of `XrHitTest` | The hit tests of the session that were not removed, in the order they were added. |
| `cameras` | list of tables | The images of the cameras of the views that a runtime of augmented reality publishes, such as the camera of a phone, each `{view, texture}`, whose `view` counts the views of `views` from 1 and whose `texture` is an [`ExternalTexture`](graphics.md#externaltexture) that shows the newest image. The function `graphics3d.renderSession` draws them behind the world by itself, as the [guide of augmented reality](../xr/augmented-reality.md#the-camera-behind-the-world) explains. |
| `depths` | list of tables | The depths of the room of the views that a runtime of augmented reality measures, each `{view, width, height, revision}`, with the size of the image of depth in pixels and a `revision` that grows with every image. The method `session:depthAt` reads a distance, and `graphics3d.renderSession` hides what stands behind the world by them. |
| `light` | table or nil | The light around the person that a runtime of augmented reality estimates, `{ambientIntensity, ambientColor, harmonics, mainIntensity, mainColor, mainDirection}`: the illuminance in lux and the `Color` of the light from every side, the nine spherical harmonics of its radiance in linear light as `Vec3` values, where light of one radiance from every side gives the illuminance of pi times that radiance, or nil where the runtime gives none, and the intensity in lux, the `Color` and the direction the strongest light travels, a `Vec3`, whose intensity is `0` where the runtime finds none. It is nil where the runtime estimates no light. |
| `layers` | list of `XrLayer` | The composition layers of the session that were not removed, in the order they were added, the lowest first. |
| `viewer` | table or nil | Where the head of the person is in the space of the session in the frame that the app updates, `{position, orientation}`: the middle of the views, turned as the first view. It is nil before the first frame. |
| `bounds` | list of `Vec2` | The bounds of the area that the person set up to walk in, a polygon on the floor of the space `stage` whose points are its `x` and its `z` in meters. The list is empty where the runtime knows no bounds or the session did not ask for `stage`, as the [guide of the rendering of XR](../xr/rendering.md#comfort-and-the-play-area) explains. |

A space, a source of input or an anchor that the runtime lost has `tracked` false and keeps the place and the turn that it had last.

The function [`graphics3d.renderSession`](graphics3d.md#graphics3drendersessionworld-session-camera-options) draws a world through the views of the session into the images that its runtime shows.

### session:locate(space)

Returns `{tracked, position, orientation}`, where the space is in the space of the session at the moment that the frame shows. A runtime without the space raises its sentence, and so does a session that does not run.

```lua
local floor = session:locate('localFloor')
if floor.tracked then
    print('The floor is ' .. -floor.position.y .. ' meters below.')
end
```

### session:boundsDistance(point)

Returns how far a point of the space of the session, a `Vec3`, lies inside the bounds, along the floor to their nearest edge, and how far outside them as a negative number. A session without bounds raises its sentence.

```lua
local head = session.viewer
if head and session:boundsDistance(head.position) < 0.3 then
    showBoundsWarning()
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

### session:requestModels(extensions)

Asks the runtime for the models of the controllers that the person holds, files of glTF that need no extension of glTF but those of the list, which `models` lists from the next frame on where the runtime draws them, as the [guide of the input of XR](../xr/input.md#controllers-and-rays) explains. A request with the extensions of the one before it changes nothing.

```lua
session:requestModels({'KHR_texture_transform'})
```

### session:readModelData(id)

Returns the file of a model of `models` as a string of the bytes of a binary file of glTF, which `graphics3d.newModelAsync` loads. A model that the runtime no longer offers raises its sentence.

```lua
local model = session.models[1]
local file = session:readModelData(model.id)
```

### session:stats()

Returns `{frames, missedFrames, frameSeconds}`: the frames that the session began, the periods of its frame rate in which the runtime showed no new frame of the app, and the seconds between the last two frames that it showed. The runtime shows the frame before again in a period that the app misses, so a count that grows means the app takes too long for the frame rate.

### session:addLayer(options)

Adds a composition layer over the views of the session and over its layers, and returns it as an `XrLayer`, which the [guide of the rendering of XR](../xr/rendering.md#composition-layers) explains. Every option is optional.

| Option | Default | Meaning |
| --- | --- | --- |
| `kind` | `'quad'` | `'quad'`, `'cylinder'`, `'equirect'` or `'cube'`. |
| `layout` | `'mono'` | `'mono'`, where both eyes see the whole image, `'sideBySide'`, where the left eye sees its left half and the right eye its right half, or `'topAndBottom'`, where the left eye sees its top half and the right eye its bottom half. A cube takes `'mono'`. |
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
local video = session:addLayer({kind = 'equirect', layout = 'sideBySide', pixelWidth = 3840, pixelHeight = 1920, owner = self})
```

### session:addAnchor(options)

Fixes a place of the space of the session in the world and returns it as an `XrAnchor`. The runtime follows the anchor as it learns more of the world, and a runtime that tracks no anchors keeps it where the app put it. Every option is optional.

| Option | Default | Meaning |
| --- | --- | --- |
| `position` | `Vec3(0, 0, 0)` | The place of the anchor in the space of the session in meters. |
| `orientation` | The identity | The turn of the anchor, a `Quat`. |
| `owner` | The default owner | The owner whose end removes the anchor. |

```lua
local hit = world:raycast(ray)
if hit then
    self.lamp = session:addAnchor({position = hit.point, owner = self})
end
```

### session:addHitTest(options)

Casts a ray into the world around the person in every frame and returns it as an `XrHitTest`, whose `hits` hold where it meets the world from the next frame on. A runtime of augmented reality finds the hits on the planes, the points, the meshes and the depth that it tracks, and a runtime that sees no world, such as `inline`, `simulator`, `openXr` or `compositorServices`, raises its sentence. Every option is optional, and a hit test without options looks ahead from the head, as from the middle of the screen of a phone.

| Option | Default | Meaning |
| --- | --- | --- |
| `space` | `'viewer'` | The space that the ray is in. |
| `origin` | `Vec3(0, 0, 0)` | Where the ray starts in its space, in meters. |
| `direction` | `Vec3(0, 0, -1)` | The direction of the ray in its space, which needs a length. |
| `kinds` | `{'plane', 'point', 'mesh', 'depth'}` | What the ray meets: the planes, the feature points, the meshes of the world and the depth of the room that the runtime tracks. |
| `owner` | The default owner | The owner whose end removes the hit test. |

```lua
self.aim = session:addHitTest({owner = self})

function Scene:update()
    local hit = self.aim.hits[1]
    if hit then
        self.reticle.position = hit.position
    end
end
```

### session:depthAt(x, y, view)

Returns the distance in meters along the axis of a view to the world at a point of its viewport, from `0` at its top left to `1` at its bottom right, read from the nearest pixel of the depth of the room. The view counts the views from 1 and is `1` by default. It returns `0` where the camera measured nothing or the point falls outside the image, and nil for a view without depth.

```lua
local meters = session:depthAt(0.5, 0.5)
if meters and meters > 0 then
    label.text = string.format('%.2f m', meters)
end
```

### session:close()

Asks the runtime to end the session, which reports `stopping` and then `ended`.

## XrLayer

A composition layer that `session:addLayer` added. Its place and the sizes of its shape are settable and take effect in the next frame, and the other properties are read-only.

| Property | Type | Meaning |
| --- | --- | --- |
| `kind` | string | `'quad'`, `'cylinder'`, `'equirect'` or `'cube'`. |
| `layout` | string | `'mono'`, `'sideBySide'` or `'topAndBottom'`. |
| `space` | string | The space that its pose is in. |
| `composed` | boolean | `true` when the runtime composes the layer, and `false` when `graphics3d.renderSession` draws it into the views. |
| `removed` | boolean | `true` once the app removed it, its owner ended or its session ended. |
| `target` | `RenderTarget` or nil | The image that the app draws the layer into in this frame, nil in a frame that the person does not see of a composed layer and once the layer was removed. A cube raises its sentence, since it has six faces. |
| `position`, `orientation` | `Vec3`, `Quat` | The pose of the layer in its space. |
| `width`, `height`, `radius`, `centralAngle`, `aspectRatio`, `centralHorizontalAngle`, `upperVerticalAngle`, `lowerVerticalAngle` | number | The sizes and angles of its shape, as the options of `session:addLayer` name them. |

### layer:faceTarget(face)

Returns the image of a face of a cube in this frame, from `1` to `6` in the order positive x, negative x, positive y, negative y, positive z and negative z, or nil as `target` is. A layer that is no cube raises its sentence.

```lua
local graphics2d = require('haylen.graphics2d')

local lens = graphics2d.newCamera()

function Scene:render()
    for face = 1, 6 do
        local target = sky:faceTarget(face)
        if target then
            graphics2d.beginTarget(target, lens)
            graphics2d.draw(faces[face], 0, 0, {width = target.width, height = target.height})
        end
    end
end
```

### layer:remove()

Removes the layer, which shows no more from the next frame on. Removing it again changes nothing.

## XrAnchor

A place fixed to the world, which `session:addAnchor` added or the runtime or an extension of XR publishes. Its properties are read-only.

| Property | Type | Meaning |
| --- | --- | --- |
| `id` | integer | The number of the anchor, which no other anchor of the session takes. |
| `tracked` | boolean | `true` while the runtime knows where the anchor is. |
| `position`, `orientation` | `Vec3`, `Quat` | Where the anchor is in the space of the session in the frame that the app updates. |
| `persistentId` | string | The name that the anchor keeps across sessions, or `''` for an anchor of this session alone. |
| `label` | string | What the anchor marks, such as the name of an image that the runtime found, or `''`. |
| `addedByApp` | boolean | `true` for an anchor that the app added, which only then removes it. |
| `removed` | boolean | `true` once the anchor left its session. |

### anchor:remove()

Removes an anchor that the app added. Removing it again changes nothing. An anchor of the runtime or of an extension raises its sentence, since they take it out themselves.

## XrHitTest

A ray that `session:addHitTest` casts into the world around the person in every frame. Its properties are read-only.

| Property | Type | Meaning |
| --- | --- | --- |
| `space` | string | The space that the ray is in. |
| `origin`, `direction` | `Vec3` | Where the ray starts and the direction it goes in its space. |
| `kinds` | list of strings | What the ray meets, from `'plane'`, `'point'`, `'mesh'` and `'depth'`. |
| `hits` | list of tables | Where the ray meets the world in the frame that the app updates, nearest first, each `{position, orientation, distance, kind, plane}`: the point in the space of the session, whose `orientation` turns its `y` axis to the normal of the surface there, its distance in meters along the ray, what the ray met, `'plane'`, `'point'`, `'mesh'`, `'depth'` or `'surface'` for a runtime that does not tell, such as a browser, and the `id` of the plane of `session.planes` that it met, `0` for none. The list is empty before the runtime published the first hits and where the ray meets nothing. |
| `removed` | boolean | `true` once the app removed it, its owner ended or its session ended. |

### hitTest:remove()

Stops the hit test, whose `hits` stay empty from then on. Removing it again changes nothing.

## XrRig

A rig that carries the space of a session through the world, so the person moves through a world larger than the room, as the [guide of the rendering of XR](../xr/rendering.md#comfort-and-the-play-area) explains. A camera that takes `origin` and `rotation` as its `position` and `rotation` draws the session from where the rig stands. The methods that take a session raise a sentence before the session drew its first frame, since the rig does not know where the head is yet.

### xr.newRig(options)

Returns a new `XrRig` with the floor of the session at the origin of the world. Every option is optional and is also a settable property of the rig.

| Option | Default | Description |
| --- | --- | --- |
| `turning` | `'snap'` | `'snap'`, which turns in steps and spares the person the sight of the world turning, or `'smooth'`. |
| `snapAngle` | `math.pi / 6` | The angle of a step in radians. |
| `turnSpeed` | `math.pi / 2` | The speed of a smooth turn in radians per second. |
| `moveSpeed` | `2` | The speed of a smooth move in meters per second. |
| `eyeHeight` | `1.6` | The height of the eyes in meters above the floor of the rig, which a calibration and a seated posture give the head. |
| `vignetteStrength` | `0.6` | How dark the edges of the views get while the person moves smoothly at full speed, from `0` for none to `1` for black. |
| `reducedMotion` | the setting of the system | Whether the rig turns only in steps and darkens the edges at once, as the person asked the system for less motion. |

```lua
local rig = xr.newRig({turning = 'smooth', eyeHeight = 1.7})
```

### Properties

| Property | Type | Description |
| --- | --- | --- |
| `turning`, `snapAngle`, `turnSpeed`, `moveSpeed`, `eyeHeight`, `vignetteStrength`, `reducedMotion` | as the options | The options of the rig, which take effect at once. |
| `position` | `Vec3` | The place in the world of the floor of the space of the session. |
| `yaw` | number | The turn of the space of the session about the vertical axis in radians. |
| `heightOffset` | number | The lift of the space of the session above the floor of the rig in meters, which a calibration and a seated posture set. |
| `origin` | `Vec3` | Where the origin of the space of the session lies in the world, the `position` lifted by the `heightOffset`, which is read-only. |
| `rotation` | `Quat` | The turn of the space of the session in the world, which is read-only. |
| `vignette` | number | How strongly the views darken toward their edges now, from `0` to `1`, which is read-only. |

### rig:viewer(session)

Returns `{position, orientation}` of the head of the person in the world, or nil before the session drew its first frame.

### rig:toWorld(pose)

Returns `{position, orientation}` of a pose of the space of the session in the world, such as a view, a location or the `aim` of a source of input.

### rig:turn(session, angle)

Turns the rig about the vertical axis through the head by the angle in radians, positive to the left, so the head stays where it is.

### rig:updateTurn(session, axis, seconds)

Turns the rig as the person steers it with a stick, from `-1` to the left to `1` to the right, over the seconds of the frame: one step each time the stick goes past `0.7` after it came back within `0.3`, or smoothly in proportion to the stick.

### rig:move(session, axis, seconds)

Moves the rig along the floor as the person steers it with a stick over the seconds of the frame, a `Vec2` whose `y` goes toward where the head looks and whose `x` goes to its right, at `moveSpeed` for a stick pushed all the way. The `y` of an action of the action map grows downward, so a forward push takes its sign turned.

```lua
function Scene:update(dt)
    local dx, dy = input.vector('move')
    rig:updateTurn(session, input.value('turn'), dt)
    rig:move(session, m.vec2(dx, -dy), dt)
    rig:update(dt)
    camera.position, camera.rotation = rig.origin, rig.rotation
end
```

### rig:teleport(session, point, facing)

Moves the rig so the feet of the person stand on the point, a `Vec3`, and turns it about the head first so the head looks along the yaw `facing` in radians, when it is given.

### rig:recenter(session, point, facing, posture)

Puts the feet of the person on the point and the head looking along the yaw `facing`. The posture `'standing'` keeps the eyes where the floor of a session in `localFloor` or `stage` puts them, and `'seated'`, like a session without a floor, lifts the head to `eyeHeight`.

### rig:calibrateHeight(session)

Lifts the space of the session so the head is at `eyeHeight` above the floor of the rig, such as when a seated person plays a standing game.

### rig:update(seconds)

Eases `vignette` toward the motion that the turns and moves of the frame made, once in every frame after the app steered the rig.

## Events

The sessions publish these events on [`haylen.events`](events.md#engine-events).

| Event | When | Data |
| --- | --- | --- |
| `xrSessionStateChanged` | A session took another state. | `{state, mode}` |
| `xrBoundsChanged` | The runtime of a session has other bounds of the area, such as once the session runs or after the person set the area up again. | `{area}`, the area inside the bounds in square meters, `0` once the runtime knows none |
| `xrHandChanged` | A hand is tracked or lost. | `{handedness, tracked}` |
| `xrBodyChanged` | The body of the person is tracked or lost. | `{tracked}` |
| `xrFaceChanged` | The face of the person is tracked or lost. | `{tracked}` |
| `xrPlaneChanged` | A plane was added, changed or removed. | `{id, change}`, with `change` `'added'`, `'changed'` or `'removed'` |
| `xrSceneMeshChanged` | A mesh of the world was added, changed or removed. | `{id, change}` |
| `xrAnchorChanged` | An anchor was added, changed or removed. | `{id, change}` |
| `xrBoundsCrossed` | The head of the person stands on the other side of the bounds than before, which the session tells first once it knows on which side the head is. | `{inside}` |

## Errors

| Message | Cause |
| --- | --- |
| `An immersive session of XR is open already. Close it before you ask for another one.` | The function `xr.requestSessionAsync` asked for an immersive session while one is open. It raises the sentence, or rejects with the code `failed` where another request opened its session while the runtimes still answered this one. |
| `The session of XR does not run, so it locates no space. Locate spaces while its state is "running", "visible" or "focused".` | The method `session:locate` ran on a session that does not run. |
| `The session of XR ended, so it takes no frame rate.` | The method `session:requestFrameRate` ran on an ended session. |
| `The session of XR ended, so it takes no scale of its views.` | The method `session:requestViewScale` ran on an ended session. |
| `The session of XR ended, so it has no models of controllers.` | The method `session:requestModels` or `session:readModelData` ran on an ended session. |
| `The session of XR ended, so it takes no foveation.` | The property `foveation` was set on an ended session. |
| `The session of XR ended, so it takes no layer.` | The method `session:addLayer` ran on an ended session. |
| `An XR session holds at most 16 layers. Remove a layer before adding another.` | The method `session:addLayer` ran on a session with 16 layers. |
| `A quad layer needs a width and a height above 0 meters.` | A quad layer took a size of 0 or less. |
| `A cylinder layer needs a radius above 0 meters, a central angle above 0 and at most a turn and an aspect ratio above 0.` | A cylinder layer took a shape that cannot show. |
| `An equirect layer needs a radius of 0 or more meters and a central horizontal angle above 0 and at most a turn.` | An equirect layer took a shape that cannot show. |
| `An equirect layer needs a lower vertical angle below its upper one, both from straight down to straight up.` | The vertical angles of an equirect layer cross or pass a pole. |
| `A cube layer takes the layout "mono" and square faces.` | A cube layer took a stereo layout or faces that are not square. |
| `The image of an XR layer of the layout "sideBySide" needs an even width, half for each eye.` | A layer side by side took an odd width. |
| `The image of an XR layer of the layout "topAndBottom" needs an even height, half for each eye.` | A layer top and bottom took an odd height. |
| `The image of an XR layer needs at least one pixel on each side.` | A layer took a pixel size of 0. |
| `The pose of an XR layer needs a finite position and a normalized orientation.` | A layer took a position that is not finite or an orientation that is not normalized. |
| `An XR layer keeps its kind, its layout, its space and the size of its image. Add another layer to change them.` | A setter of a layer tried to change what the layer keeps. |
| `The XR layer was removed, so it takes no shape.` | A property of a removed layer was set. |
| `A cube layer has an image for each of its six faces. Draw them through "faceTarget".` | The property `target` was read on a cube layer. |
| `Only a cube layer has faces. Draw the other layers through "target".` | The method `layer:faceTarget` ran on a layer that is no cube. |
| `The session of XR ended, so it takes no blend mode.` | The property `blendMode` was set on an ended session. |
| `The session of XR does not run, so it takes no anchor. Add anchors while its state is "running", "visible" or "focused".` | The method `session:addAnchor` ran on a session that does not run. |
| `The pose of an anchor of XR needs a finite position and a normalized orientation.` | The method `session:addAnchor` took a `position` that is not finite or an `orientation` that is not normalized. |
| `An XR session holds at most 256 anchors. Remove an anchor before adding another.` | The method `session:addAnchor` ran on a session with 256 anchors. |
| `The session of XR does not run, so it takes no hit test. Add hit tests while its state is "running", "visible" or "focused".` | The method `session:addHitTest` ran on a session that does not run. |
| `A hit test of XR needs a finite origin and a direction with a length.` | The method `session:addHitTest` took a direction of length 0 or a value that is not finite. |
| `A hit test of XR meets at least one of planes, points, meshes and depth.` | The option `kinds` of `session:addHitTest` named none of `'plane'`, `'point'`, `'mesh'` and `'depth'`. |
| `An XR session holds at most 64 hit tests. Remove a hit test before adding another.` | The method `session:addHitTest` ran on a session with 64 hit tests. |
| `The anchor comes from the runtime of XR or an extension of a plugin, which takes it out itself.` | The method `anchor:remove` ran on an anchor that the app did not add. |
| `The session of XR has no bounds. Ask for the space "stage" when the session opens, on a runtime that knows the area that the person walks in.` | The method `session:boundsDistance` ran on a session without bounds. |
| `The XR session drew no frame yet, so the rig does not know where the head of the person is. Steer the rig once the session runs.` | A method of `XrRig` that takes a session ran before its first frame. |
| `The "snapAngle" of a rig of XR is an angle in radians above 0.` | The option or property `snapAngle` took 0 or less. |
| `The "turnSpeed" of a rig of XR is a speed in radians per second above 0.` | The option or property `turnSpeed` took 0 or less. |
| `The "moveSpeed" of a rig of XR is a speed in meters per second above 0.` | The option or property `moveSpeed` took 0 or less. |
| `The "eyeHeight" of a rig of XR is a height in meters of 0 or more.` | The option or property `eyeHeight` took a negative height. |
| `The "vignetteStrength" of a rig of XR is a strength from 0 to 1.` | The option or property `vignetteStrength` took a strength outside `0` to `1`. |
| `The seconds of a frame that steers a rig of XR are 0 or more.` | A method of `XrRig` took negative seconds. |
| `The "<name>" of a rig of XR takes finite numbers.` | A property or a method of `XrRig` took a place, an angle or a stick that is not finite, such as one divided by a length of 0. The rig stays as it was. |
| `No runtime of XR of this platform or of a plugin of the app runs "<mode>" sessions. <reasons>` | No runtime opens a session of the mode of `xr.requestSessionAsync`. The reasons of the runtimes follow, and the promise rejects with the code `unsupported` or `denied`. |
| `The runtime of XR ended the session before it began.` | The runtime closed a session while it opened, such as when the person refused it. |
| `The runtime "<runtime>" has no feature "<name>", which the session needs.` | The runtime `inline` or `simulator` runs a session whose required feature it lacks. |
| `The runtime "inline" tracks nothing, so its sessions take only the spaces "viewer" and "local".` | An `inline` session asked for another `space`. |
| `The runtime "inline" tracks nothing, so it locates only the spaces "viewer" and "local".` | The method `session:locate` of an `inline` session got another space. |
| `The runtime "<runtime>" takes no frame rate, since the window paces its sessions. Set the frame rate of the window instead.` | The method `session:requestFrameRate` ran on an `inline` or `simulator` session. |
| `The runtime "inline" draws its view at the size of the window. Set the pixel density of the window instead.` | The method `session:requestViewScale` ran on an `inline` session. The runtime `simulator` says the same of its views. |
| `The runtime "<runtime>" draws into the window, which no lens blurs, so it has no foveation.` | The property `foveation` was set on an `inline` or `simulator` session. |
| `The runtime "<runtime>" draws into the window, which shows no world behind it, so its blend mode is "opaque".` | The property `blendMode` was set to another mode on an `inline` or `simulator` session. |
| `The runtime "<runtime>" has no models of controllers.` | The method `session:readModelData` ran on an `inline` or `simulator` session. |
| `The extension "<name>" of XR failed to start with a session. <problem>` | Reported as an error of the engine when the extension of a plugin does not start. The session opens without it. |
| `The extension "<name>" of XR failed a frame and left the session. <problem>` | Reported as an error of the engine when the extension of a plugin fails. The session goes on without it. |
| `The controllers of the runtime "simulator" have no motors.` | `input.rumbleDevice` ran on a controller of a `simulator` session. |
