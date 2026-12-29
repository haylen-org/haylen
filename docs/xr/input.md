# 🎮 Input of XR

This page covers how an app reads the people in a session of XR: the sources of input that a runtime reports, the actions of the app that a runtime reads through its own bindings, the controllers with their models and rays, the hands, the body and the face of the person, and the planes, meshes and anchors of the world around them.

## Sources of input

A source of input is what the person acts with in a session: a controller, a hand that the runtime tracks, the gaze of a headset without controllers, a finger on the screen of a phone or a pinch that the system aims. The session lists the sources of the frame in `session.inputSources`, read with the views in the stage `haylen.stage.input`, each with its number, its hand, the mode of its ray, whether it is a hand that the runtime tracks with no controller in it, the profile of its controller and two locations in the space of the session. The aim is the ray that the source points with, which starts at its position and runs along the negative z axis of its orientation, and the grip is where the hand holds it, which a model of the controller stands at. A source that nobody holds, such as the gaze or a finger on the screen, has no grip. The profile names the kind of controller in the registry of input profiles of XR, such as `oculus-touch-v3`, where the runtime tells it.

| Mode of the ray | Source |
| --- | --- |
| `trackedPointer` | A controller or a tracked hand, which points where the person points it. |
| `gaze` | The head, which points where the person looks. |
| `screen` | A finger on the screen of a phone, whose ray runs from the camera through the place it touches. |
| `transientPointer` | A pointer that exists only while the person acts, such as a pinch that the system aims with the eyes, so the app never learns where the person looks before the pinch. |

The buttons, triggers, sticks and touches of a source reach the action map as an [input device](../input/input.md#devices-of-plugins) of the layout of its hand, `xrLeftHand`, `xrRightHand` or `xrPointer` for a source without a hand, so gameplay binds `<xrRightHand>/trigger` like any other control, in the frame that the runtime reports it. The controls follow the standard mapping of XR controllers on every runtime. The primary action of a source, the select of a pinch, a gaze or a tap, presses its trigger, and a press that starts and ends between two frames still presses it in one frame.

| Control | Kind | Meaning |
| --- | --- | --- |
| `trigger` | `button` | How far the trigger is pressed, from 0 to 1, or the select of a source without buttons. |
| `squeeze` | `button` | How far the grip button is pressed, or the squeeze of a hand. |
| `thumbstick` | `vector2` | The thumbstick, with x to the right and y down, as every stick of the input. |
| `touchpad` | `vector2` | The place of the thumb on the touchpad, with x to the right and y down. |
| `thumbstickPress`, `touchpadPress` | `button` | The click of the thumbstick and of the touchpad. |
| `primary`, `secondary` | `button` | The two buttons of the face, such as A and B or X and Y. |
| `menu` | `button` | The menu button, which runtimes that keep it for the system never press. |
| `triggerTouch`, `thumbstickTouch`, `touchpadTouch`, `primaryTouch`, `secondaryTouch` | `button` | Whether a finger rests on the control, on controllers that sense it. |

The app runs the motor of a controller through the rumble of its device, with `input.rumbleDevice(source.device, options)`, where a controller has one motor that runs at the stronger of the two strengths. A source without a motor raises the sentence of its runtime. A source leaves the list and its device leaves the input once the person puts the controller down or lifts the finger, and every source leaves while the session does not run.

```lua
local input = require('haylen.input')

function Scene:update(dt)
    for _, source in ipairs(self.session.inputSources) do
        if source.handedness == 'right' and source.grip then
            self.sword.position = source.grip.position
            self.sword.rotation = source.grip.orientation

            if input.controlPressed('<xrRightHand>/trigger') then
                self:swing()
                input.rumbleDevice(source.device, {high = 0.8, duration = 0.05})
            end
        end
    end
end
```

## Actions of the app

A runtime that keeps bindings of its own, as OpenXR does, reads the actions of the app itself, so the person sees them by name in the screens of the runtime and can move each one to another button. When a session opens, the engine hands the runtime every action of the default action map whose bindings to the controls of the hands all sit in its list `bindings`, carry no dead zone, scale or inversion and name a control that fits its type: a `thumbstick` or a `touchpad` for a `vector` action, and any other control for a `button` or an `axis` action. The runtime binds each one to the same controls of every controller that has them, and the session reads its state in every frame through a [source of the action](../input/input.md#sources-of-actions) that stands in for the layouts `xrLeftHand` and `xrRightHand`. So a button that the person moved away no longer presses the action, while its other bindings, such as keys, still read, and the sources end when the session stops running.

An action whose bindings to the hands use a direction list, a modifier or a control of another kind keeps reading the controls of the hands as the action map binds them, and so does an action that the app defines once the session started, which the runtime cannot add to the bindings it already took. Define the actions before the session opens, so the runtime shows every one of them.

```lua
local input = require('haylen.input')

input.defineAction({name = 'grab', type = 'button', bindings = {'<xrLeftHand>/squeeze', '<xrRightHand>/squeeze', 'key:g'}})
input.defineAction({name = 'move', type = 'vector', bindings = {'<xrLeftHand>/thumbstick', 'stick:left'}})
```

## Controllers and rays

The function `graphics3d.newXrControllers(world, options)` of Lua, `graphics3d::XrControllers3D` in C++, shows the sources of input of a session in a render world and casts their rays, so an app points at what it shows without drawing a controller of its own. A controller that a hand holds shows the model that the runtime draws for it where the runtime has one, and otherwise a model of a controller made for Haylen at its grip. The model of the runtime is the one that the person knows from the system, a file of glTF that loads on the task pool, whose trigger, buttons and stick the runtime moves and hides in every frame. OpenXR gives it through `XR_EXT_render_model` and `XR_EXT_interaction_render_model`, while WebXR, visionOS and the runtimes `simulator` and `inline` have none, and a file that does not load leaves the model of Haylen with a warning in the log. An app that draws its controllers itself asks for the same models with `session:requestModels(extensions)` and reads them in `session.models` and `session:readModelData(id)`, `xr::Session::requestModels`, `getModels` and `readModelData` in C++. In the model of Haylen the trigger turns, the squeeze moves in, the thumbstick tilts and the buttons sink as the person presses them, and each control that a finger presses or touches lights up. A tracked hand, whose `hand` is `true`, shows no controller. The ray of every source starts at its aim and meets the first pickable mesh of the world within its length, and a beam shows it up to that mesh with a dot where it meets it, while the gaze and a finger on a screen show only the dot. Each frame, `controllers:update(session, camera)` places them through the camera that places the space of the session in the world, and `controllers.rays` lists what each ray met, the same hit that `world:raycast` reports, while the event `press` names the mesh under the ray of the hand that pressed. Its meshes are not pickable, so no ray meets a controller.

```lua
local graphics3d = require('haylen.graphics3d')

function Scene:enter()
    self.controllers = graphics3d.newXrControllers(self.world)
    self.controllers:on('press', function(event)
        if event.instance and event.button == 'trigger' and not event.taken then
            self:pick(event.instance)
        end
    end, {owner = self})
end

function Scene:update(dt)
    self.controllers:update(self.session, self.camera)
    for _, ray in ipairs(self.controllers.rays) do
        if ray.hit then
            self:markPoint(ray.source, ray.hit.point)
        end
    end
end
```

The rays also tell what they do. `controllers:on(event, fn, {owner})` in Lua and `XrControllers3D::onRay` in C++ hear a ray `enter` a pickable mesh, `move` over it, `leave` it, and the trigger or the squeeze of its source `press` and `release`, each with the mesh, the hit with the coordinate of the texture where the ray meets it and the button. A release names the mesh of its press, also once the ray slid off it, so what an app drags stays held until the hand lets go. The listeners run inside the update, after it placed every source.

The rays press the [panels of GUIs](../3d/world-guis.md#panels-in-a-headset) of the world without any code. The trigger, and the pinch of a hand, is the press, a drag scrolls, and each hand has a pointer of its own, so both press at once. The field `taken` of every event tells that a panel took it, so the app leaves alone what the GUI answered.

```lua
local m = require('haylen.math')

self.controllers:on('enter', function(event)
    event.instance.tint = m.color(1, 0.9, 0.6)
end, {owner = self})

self.controllers:on('leave', function(event)
    event.instance.tint = m.color(1, 1, 1)
end, {owner = self})
```

## The body and the face

A session with the feature `bodyTracking` tracks the body of a person and one with the feature `faceTracking` the face, on a device that does: the body and the face of the person who wears a headset, or those of the person whom the camera of a phone sees.

- The `body` holds 22 joints by the names of the humanoid profile, from `hips` to `rightToes`, each with its position, its turn and a confidence from `0` for a guess of the runtime to `1`. A joint that the runtime does not track, such as those of the legs on a headset that follows the upper body, has `tracked` false.
- The `face` holds the weights of 52 expressions by name, such as `jawOpen`, `eyeBlinkLeft` and `mouthSmileRight`, from `0` to `1`, how sure the runtime is of the upper and of the lower half of the face, and the `location` of the head where the runtime tells it.

The turn of a joint counts from one pose for every device: the person stands upright and looks along the negative z axis, with the arms out to the sides and the palms down, as a T. In that pose no joint has a turn, so an avatar follows the person from its own rest pose, whatever the axes of its bones are. The events `xrBodyChanged` and `xrFaceChanged` tell as the runtime finds or loses each one.

An avatar takes both through its animator, as the [guide of 3D animation](../3d/animation.md#skeleton-modifiers) describes: the skeleton modifier `trackedBody` moves its bones, `trackedFace` the bones of its face, and the weights of the expressions drive the [morph targets](../3d/animation.md#face-expressions) of the same names.

```lua
local haylen = require('haylen')
local xr = require('haylen.xr')

function Scene:startVr()
    haylen.spawn(function()
        self.session = xr.requestSessionAsync({
            mode = 'immersiveVr',
            optional = {'bodyTracking', 'faceTracking'},
            owner = self,
        }):await()
        self.avatar:addModifier('body', {
            kind = 'trackedBody',
            bones = {hips = 'Hips', chest = 'Spine2', head = 'Head', leftUpperArm = 'LeftArm', leftLowerArm = 'LeftForeArm', leftHand = 'LeftHand'},
            minConfidence = 0.2,
        }, {target = self.origin})
    end, {owner = self})
end

function Scene:update(dt)
    local face = self.session and self.session.face
    if face and face.tracked and face.expressions.jawOpen > 0.5 then
        self:openVisor()
    end
end
```

| Platform | Body | Face |
| --- | --- | --- |
| Headsets of OpenXR | Where the runtime offers one of the extensions of the [OpenXR guide](openxr.md#the-body-and-the-face) | Where the runtime offers one of the extensions of the [OpenXR guide](openxr.md#the-body-and-the-face) |
| iPhone and iPad | Through a runtime of a plugin that runs the body tracking of ARKit, as the [guide of augmented reality](augmented-reality.md#a-runtime-of-a-plugin) describes | Through a runtime of a plugin that runs the face tracking of ARKit |
| visionOS | None, since the system gives apps no body | None, since the system gives apps no face |
| Web | None, as the [WebXR guide](webxr.md) explains | None, since browsers track no face |

A session that requires a feature that its runtime does not grant fails with the reason, so an app that plays without it names it in `optional` and reads `session.features`.

## Hands, planes, meshes and anchors

A session tracks the world around the person through its runtime and through the extensions of XR that plugins add, which the section [extensions](plugins.md#extensions) explains. All of them publish into the same lists of the session, so the app reads one hand, one floor or one anchor the same way whoever found it.

- The `hands` are the left hand and then the right hand, each with its 26 joints of the hand skeleton of XR by name, from `palm` and `wrist` to `littleTip`, how far it pinches, from `0` to `1`, and the ray it aims with. A hand that nobody tracks has `tracked` false.
- The `planes` are the flat surfaces of the world, such as the floor, a wall or a table, each with its pose, whose `y` axis is its normal, its alignment, a label such as `floor`, and its outline in the `x` and `z` of its pose.
- The `sceneMeshes` are the meshes of the surfaces of the world, such as a room with its furniture, whose `revision` grows whenever the mesh changes, so the app builds a mesh or a collider of it again only for a new revision.
- The `anchors` are places fixed to the world that the runtime follows as it learns more of the world, so what the app places at one stays where the person saw it.

Each list tells of its changes through the events `xrHandChanged`, `xrPlaneChanged`, `xrSceneMeshChanged` and `xrAnchorChanged`, once a frame before the app updates. The app adds anchors with `session:addAnchor`, which belong to an owner and end with it. A runtime that tracks no anchors, such as `inline`, keeps an anchor of the app where the app put it, so an app places what it shows the same way on every device. The runtime and the extensions publish anchors of their own too, such as the persistent anchors of earlier sessions, whose `persistentId` names them, or an image that the runtime found, whose `label` names it, and only they take those out.

The function `graphics3d.newXrHands(world, options)` of Lua, `graphics3d::XrHands3D` in C++, draws the tracked hands in a render world, with a sphere for each joint and a cylinder for each bone, and the tips of the thumb and the index finger light up as the hand pinches.

```lua
local events = require('haylen.events')
local graphics3d = require('haylen.graphics3d')

function Scene:enter()
    self.hands = graphics3d.newXrHands(self.world)
    events.on('xrPlaneChanged', function(changed)
        if changed.change == 'added' then
            self:placeTableOn(changed.id)
        end
    end, {owner = self})
end

function Scene:placeTableOn(id)
    for _, plane in ipairs(self.session.planes) do
        if plane.id == id and plane.label == 'floor' then
            self.table = self.session:addAnchor({position = plane.position, owner = self})
        end
    end
end

function Scene:update(dt)
    self.hands:update(self.session, self.camera)
    local pinch = self.session.hands[2].pinch
    self.grabbing = pinch > 0.8
end
```
