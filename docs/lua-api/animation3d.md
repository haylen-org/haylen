# 📖 `haylen.animation3d`

The module `haylen.animation3d` animates 3D models and scenes. It makes tracks, the keys of one property of a node, a bone or a component over time, gathers them into clips with their events, reads the clips of glTF files, edits clips into new ones and plays them with clip players. It also makes the skeletons, poses, skins and skin weights of characters, bends their vertices on the CPU, poses crowds in pose batches, plays clips on the nodes of 3D trees with animators, plays cinema sequences of clips, camera cuts, sounds, events and keys over nodes with timelines, places nodes at bones with bone attachments and blends the morph targets of meshes. Times are in seconds, positions in meters and angles in radians. The [3D animation guide](../3d/animation.md) explains how the parts fit together.

```lua
local animation3d = require('haylen.animation3d')
```

## Functions

The module has these functions. Each one is described in the section of what it makes.

| Function | Returns | Section |
| --- | --- | --- |
| [`animation3d.newTrack(description)`](#animation3dnewtrackdescription) | A track of keys | [Track3D](#track3d) |
| [`animation3d.newClip(description)`](#animation3dnewclipdescription) | A clip of tracks and events | [Clip3D](#clip3d) |
| [`animation3d.clipFromGltf(document, animation)`](#animation3dclipfromgltfdocument-animation) | The clip of a glTF animation | [Clip3D](#clip3d) |
| [`animation3d.clipsFromGltf(document)`](#animation3dclipsfromgltfdocument) | The clips of every glTF animation | [Clip3D](#clip3d) |
| [`animation3d.clipFromMorphSequence(target, targetCount, options)`](#animation3dclipfrommorphsequencetarget-targetcount-options) | A clip that shows morph targets in turn | [Clip3D](#clip3d) |
| [`animation3d.newClipPlayer(clip, options)`](#animation3dnewclipplayerclip-options) | A player of a clip | [ClipPlayer3D](#clipplayer3d) |
| [`animation3d.newTimeline(description)`](#animation3dnewtimelinedescription) | A cinema sequence over nodes | [Timeline3D](#timeline3d) |
| [`animation3d.newTimelinePlayer(timeline, root, options)`](#animation3dnewtimelineplayertimeline-root-options) | A player of a sequence on the nodes under a root | [TimelinePlayer3D](#timelineplayer3d) |
| [`animation3d.animator(component)`](#animation3danimatorcomponent) | The handle of an animator component of a node | [Animator3D](#animator3d) |
| [`animation3d.addModifierKind(name, factory, options)`](#animation3daddmodifierkindname-factory-options) | The connection of a kind of skeleton modifier | [SkeletonModifier3D](#skeletonmodifier3d) |
| [`animation3d.modifierKinds()`](#animation3dmodifierkinds) | The names of the kinds of skeleton modifiers | [SkeletonModifier3D](#skeletonmodifier3d) |
| [`animation3d.newAnimatorGroup()`](#animation3dnewanimatorgroup) | An empty group of animators | [AnimatorGroup3D](#animatorgroup3d) |
| [`animation3d.newSkeleton(bones)`](#animation3dnewskeletonbones) | A skeleton of a list of bones | [Skeleton3D](#skeleton3d) |
| [`animation3d.skeletonFromGltf(document, skin)`](#animation3dskeletonfromgltfdocument-skin) | The skeleton of a glTF skin, or of every skin | [Skeleton3D](#skeleton3d) |
| [`animation3d.newBoneMap(skeleton, bones)`](#animation3dnewbonemapskeleton-bones) | The bones of a skeleton that play the humanoid profile | [BoneMap3D](#bonemap3d) |
| [`animation3d.newPose(skeleton)`](#animation3dnewposeskeleton) | A pose at the rest pose | [Pose3D](#pose3d) |
| [`animation3d.newSkin(skeleton, joints)`](#animation3dnewskinskeleton-joints) | A skin of a list of joints | [Skin3D](#skin3d) |
| [`animation3d.skinFromGltf(document, skin, skeleton)`](#animation3dskinfromgltfdocument-skin-skeleton) | The skin of a glTF skin | [Skin3D](#skin3d) |
| [`animation3d.skinWeightsFromGltf(document, mesh, skin, options)`](#animation3dskinweightsfromgltfdocument-mesh-skin-options) | The skin weights of a glTF primitive | [SkinWeights3D](#skinweights3d) |
| [`animation3d.newPoseBatch(skin)`](#animation3dnewposebatchskin) | An empty pose batch | [PoseBatch3D](#posebatch3d) |
| [`animation3d.newMorphTargets(vertexCount, targets)`](#animation3dnewmorphtargetsvertexcount-targets) | The morph targets of a mesh | [MorphTargets3D](#morphtargets3d) |
| [`animation3d.morphTargetsFromGltf(document, mesh, options)`](#animation3dmorphtargetsfromgltfdocument-mesh-options) | The morph targets of a glTF primitive | [MorphTargets3D](#morphtargets3d) |

The field [`animation3d.faceExpressions`](#animation3dfaceexpressions) lists the names of the face blend shapes, as the section [MorphTargets3D](#morphtargets3d) describes, and the field [`animation3d.humanoidBones`](#animation3dhumanoidbones) lists the bones of the humanoid profile, as the section [BoneMap3D](#bonemap3d) describes.

### The boneAttachment component

A component of the type `boneAttachment3d` of [`haylen.nodes3d`](nodes3d.md) places its node at a bone of the pose of an [`Animator3D`](#animator3d), the nearest one above it or that of the node that `target` names, in the late phase of each frame, as the [3D animation guide](../3d/animation.md#nodes-that-follow-a-bone) explains. It works through `node:addComponent('boneAttachment3d', properties)` and the members of `Component3D`, with these properties:

| Property | Kind | Default | Meaning |
| --- | --- | --- | --- |
| `target` | string | `''` | The path of the node with the animator, looked for from the nearest node above and then from the roots, or an empty text for the nearest animator above. |
| `bone` | string | `''` | The name of the bone it follows. |
| `offsetPosition` | vec3 | `{0, 0, 0}` | The offset in meters in the space of the bone. |
| `followPosition`, `followRotation`, `followScale` | boolean | `true` | Whether it takes the position, the rotation and the scale of the bone, or keeps its own. |
| `offsetRotation` | quat | no turn | The turn from the bone. A rotation without a length raises `The bone attachment property "offsetRotation" takes a rotation with a length.`. |

Another property raises `The "boneAttachment3d" component has no property "<name>".`. An attachment without its bone stays where it is and logs `The bone attachment of "<path>" finds no animator above it whose skeleton holds the bone "<bone>", so it stays where it is.` once, with `at the node "<target>"` instead of `above it` for one with a `target`.

```lua
local animation3d = require('haylen.animation3d')
local m = require('haylen.math')
local nodes = require('haylen.nodes')
local nodes3d = require('haylen.nodes3d')

local nodesWorld = nodes.newWorld()
local tree = nodes3d.tree(nodesWorld)
local robot = tree:add({name = 'Robot', children = {{name = 'Lamp'}}})
local animator = animation3d.animator(robot:addComponent('animator3d'))
animator.skeleton = animation3d.newSkeleton({{name = 'Body'}, {name = 'Head', parent = 1, position = m.vec3(0, 1.6, 0)}})
robot:find('Lamp'):addComponent('boneAttachment3d', {bone = 'Head', offsetPosition = m.vec3(0, 0.3, 0)})
```

### Enum names

| Field | Names |
| --- | --- |
| `type` of a track | `'number'`, `'vec2'`, `'vec3'`, `'vec4'`, `'quat'`, `'color'`, `'weights'`, `'boolean'`, `'string'` |
| `interpolation` | The [interpolations](animation.md#interpolations) of `haylen.animation`: `'step'`, `'linear'`, `'cubicSpline'`, `'bezier'` |
| `storage` | `'float'`, `'quantized'` |
| `loop` | The [loop modes](animation.md#loop-modes) of `haylen.animation`: `'loop'`, `'once'`, `'pingPong'` |
| `mode` of a layer | `'override'`, `'additive'` |

## Track3D

A `Track3D` holds the keys of one property of one target. It never changes once made.

| Property | Type | Meaning |
| --- | --- | --- |
| `target` | string | The node or bone it moves. |
| `property` | string | The property it moves. |
| `type` | string | The type of its values. |
| `interpolation` | string | How values run between its keys. |
| `storage` | string | `'float'`, or `'quantized'` for values in 16-bit steps. |
| `keyCount` | integer | The number of keys. |
| `componentCount` | integer | The numbers that a sample writes, one for a string track. |
| `min` and `max` | number | The smallest and the largest value that a sample gives, `-math.huge` and `math.huge` for a track that names none. |
| `startTime` and `endTime` | number | The times of the first and the last key. |
| `quantizationError` | number | The most that quantizing moved a value, `0` for floats. |
| `memorySize` | integer | The bytes that its keys take. |

### animation3d.newTrack(description)

Returns a [`Track3D`](#track3d) of the keys of the table `description`, whose unknown keys raise `Unknown option "<key>".`:

| Key | Default | Meaning |
| --- | --- | --- |
| `target` | `''` | The node or the bone that the track moves, by its name. |
| `property` | required | What moves: `'position'`, `'rotation'`, `'scale'` and `'weights'` for the transform and the morph weights, `'visible'` with boolean keys for whether the node shows, a property of a component of the target as `'<component>.<property>'`, such as `'light3d.intensity'`, which an [animator](#animator3d) writes, or the path of any other value, such as `'mood'`. |
| `type` | `'number'` | The type of the values, one of the [enum names](#enum-names). |
| `interpolation` | `'linear'` | How values run between keys, one of the [enum names](#enum-names). Booleans and strings take `'step'`. |
| `times` | required | The time of each key, a list of numbers or a `FloatBuffer` of [`haylen.collections`](collections.md), each of zero seconds or more and none before the one before it. |
| `values` | none | The components of each key in order, a list of numbers or a `FloatBuffer`. A `'cubicSpline'` track holds the in tangent, the value and the out tangent of each key in a row, with tangents in units per second. A `'weights'` track holds as many weights for each key as its values give. A `'quat'` track holds unit quaternions `x, y, z, w` and a `'color'` track linear colors `r, g, b, a`. |
| `handles` | none | For a `'bezier'` track, four numbers for each component of each key: the time and the value of its in handle and of its out handle as offsets from the key. The in handle comes at or before its key and the out handle at or after it, each within the time to the key next to it. |
| `strings` | none | For a `'string'` track, the string of each key. |
| `min` and `max` | `-math.huge` and `math.huge` | The smallest and the largest value that a sample gives in each component. Where the curve between two keys passes one of them, the sample takes the nearest value inside. A `'quat'`, `'boolean'` or `'string'` track takes neither. |

A `min` above the `max` raises `The "<property>" track of "<target>" takes values from <min> to <max>, while its smallest value lies at or below its largest.`, and either one on a track whose type takes none raises `The "<property>" track of "<target>" names a smallest or a largest value, which a track of the type "<type>" does not take.`.

```lua
local animation3d = require('haylen.animation3d')

local glow = animation3d.newTrack({target = 'Lamp', property = 'light3d.intensity', times = {0, 0.5, 1}, values = {1, 4, 1}})
local mood = animation3d.newTrack({target = 'Hero', property = 'mood', type = 'string', interpolation = 'step', times = {0, 2}, strings = {'calm', 'angry'}})
print(glow:sample(0.25), mood:sample(3)) -- 2.5 angry
```

### track:sample(time)

Returns the value at a time: a number, a boolean, a string, a `Vec2`, a `Vec3`, a `Vec4`, a `Quat`, a `Color` or a list of weights. A time before the first key gives the first value and a time after the last key the last value. A cubic spline of rotations whose tangents lead it through values that make no rotation, a quaternion of length zero or one too long for a float, raises `The "<property>" track of "<target>" passes through values that make no rotation at <time> seconds. Make the tangents of its keys smaller.`.

```lua
local animation3d = require('haylen.animation3d')

local track = animation3d.newTrack({target = 'Face', property = 'weights', type = 'weights', times = {0, 1}, values = {0, 1, 1, 0}})
local weights = track:sample(0.25)
print(weights[1], weights[2]) -- 0.25 0.75
```

### track:times(), track:values() and track:handles()

Return the times, the values and the handles of the keys as new `FloatBuffer` values, in the layout of `animation3d.newTrack`. Quantized values come back as the floats they stand for.

### track:strings()

Returns the list of the strings of a string track.

### Editing a track

A track never changes once made, and each of these methods returns a new track made from its keys, the way the methods of a clip do for every track of the clip, so an app edits one track and builds a clip from the result with `animation3d.newClip`.

| Method | Returns |
| --- | --- |
| `track:shifted(seconds)` | The keys `seconds` later. A key that would come before zero raises an error that says so. |
| `track:trimmed(start, finish)` | The part from `start` to `finish`, moved to start at zero, with keys of the exact values at both ends. |
| `track:appended(next, offset)` | The keys of the track followed by the keys of the track `next`, `offset` seconds later. A track of another target, property, type, interpolation, count of components or range of values raises an error that says so. |
| `track:resampled(framesPerSecond, start, finish)` | Keys at a fixed rate from `start` to `finish`, the whole track unless the call names them, with linear interpolation, or steps for a track of steps. |
| `track:optimized(tolerance)` | The fewest keys that bring back every key within `tolerance`, in the units of the track and in radians for rotations. |
| `track:quantized()` | The values in 16-bit steps. A boolean, string or Bezier track raises an error that says so. |

```lua
local animation3d = require('haylen.animation3d')

local wave = clip:track('Hand', 'rotation')
local slower = wave:resampled(30):shifted(0.5)
local edited = animation3d.newClip({name = 'wave', tracks = {slower, clip:track('Arm', 'rotation')}})
```

## Clip3D

A `Clip3D` holds the tracks and events of one animation. It never changes once made, and every edit returns a new clip.

| Property | Type | Meaning |
| --- | --- | --- |
| `name` | string | The name of the clip. |
| `duration` | number | How long it lasts in seconds. |
| `valueCount` | integer | The numbers that a sample writes, the components of every track one after another. |
| `memorySize` | integer | The bytes that the keys of its tracks take. |
| `tracks` | list | Its [`Track3D`](#track3d) values, in order. |
| `events` | list | Its events, each `{time, name, data}`, in the order of their times. |

### animation3d.newClip(description)

Returns a [`Clip3D`](#clip3d) of the table `description`, whose unknown keys raise `Unknown option "<key>".`:

| Key | Default | Meaning |
| --- | --- | --- |
| `name` | `''` | The name of the clip. |
| `tracks` | none | A list of [`Track3D`](#track3d) values, at most one for each property of a target. |
| `events` | none | A list of events, each `{time, name, data}`, where `data` is any value that JSON holds and that players hand to their listeners. |
| `duration` | the last key or event | How long the clip lasts, at least until its last key and event. |

```lua
local animation3d = require('haylen.animation3d')

local open = animation3d.newClip({
    name = 'open',
    tracks = {animation3d.newTrack({target = 'Door', property = 'angle', times = {0, 1}, values = {0, 1.5}})},
    events = {{time = 0.9, name = 'creak', data = {volume = 0.5}}},
})
print(open.duration, open.valueCount) -- 1.0 1
```

### animation3d.clipFromGltf(document, animation)

Returns the [`Clip3D`](#clip3d) of an animation table of a `GltfDocument3D` of [`haylen.gltf`](gltf.md). Each channel that targets a node becomes a track, with `position`, `rotation`, `scale` or `weights` and the interpolation of its sampler, and each channel of `KHR_animation_pointer` becomes the tracks of what its pointer names, as the [clips of glTF files](../3d/animation.md#clips-of-gltf-files) list. A track names its node by its name when no other node of the file takes it, and otherwise by the glTF pointer of the node, such as `/nodes/3`. A table that is not an animation of the document raises `The argument 2 is not a table of the list "animations" of this document.`.

```lua
local animation3d = require('haylen.animation3d')
local gltf = require('haylen.gltf')

local document = gltf.read('models/robot.glb')
local wave = animation3d.clipFromGltf(document, document.animations[1])
print(wave.name, wave.tracks[1].target, wave.tracks[1].property)
```

### animation3d.clipsFromGltf(document)

Returns the list of the clips of every animation of a `Document`, in the order of the file.

```lua
local animation3d = require('haylen.animation3d')
local gltf = require('haylen.gltf')

for _, clip in ipairs(animation3d.clipsFromGltf(gltf.read('models/robot.glb'))) do
    print(clip.name, clip.duration)
end
```

### animation3d.clipFromMorphSequence(target, targetCount, options)

Returns a [`Clip3D`](#clip3d) with one `weights` track of `target` that shows each of `targetCount` morph targets fully at its frame and fades into the next. The optional table `options` takes `name` (default `''`), `framesPerSecond` (default `30`) and `loop` (default `true`), which fades the last target back into the first, so a looping player wraps without a jump. Unknown keys raise `Unknown option "<key>".`.

```lua
local animation3d = require('haylen.animation3d')

local talk = animation3d.clipFromMorphSequence('Mouth', 8, {name = 'talk', framesPerSecond = 12})
print(talk.duration) -- 0.66666668653488
```

### clip:track(target, property)

Returns the track of a property of a target, or nil.

### clip:offset(target, property)

Returns the place of the first number of a track in what `clip:sample` writes, counted from one, or nil for a track that the clip lacks.

### clip:sample(time, buffer, first)

Writes the value of every track at a time into a `FloatBuffer`, from its value `first` on, `1` by default. A string track writes the index of its key from zero, and a boolean track `0` or `1`. A buffer without room raises `A sample of the clip "<name>" takes <count> values and <tracks> cursors, while <size> values and <tracks> cursors were given.`.

```lua
local animation3d = require('haylen.animation3d')
local collections = require('haylen.collections')
local gltf = require('haylen.gltf')

local document = gltf.read('models/robot.glb')
local clip = animation3d.clipFromGltf(document, document.animations[1])
local values = collections.newFloatBuffer(clip.valueCount)
clip:sample(0.5, values)
local hips = clip:offset('Hips', 'rotation')
print(values[hips], values[hips + 3])
```

### clip:renamed(name)

Returns the same clip with another name.

### clip:trimmed(start, end)

Returns the part from `start` to `end`, moved to start at zero, with its events. Ends outside the clip or out of order raise `A trim of the clip "<name>" runs within its <duration> seconds from a start to an end at or after it, while it was given <start> and <end>.`.

### clip:joined(other)

Returns this clip followed by `other`. Tracks of the same property of the same target join, and a track of one clip alone holds its value through the other. A track whose keys end before its clip, or start after the start of `other`, holds its value there too. Two such tracks of different types, interpolations, counts of components or ranges of values raise `The "<property>" track of "<target>" joins only a track of the same target, property, type, interpolation, number of components and range of values, while the "<property>" track of "<target>" differs.`.

### clip:resampled(framesPerSecond)

Returns the clip with keys at a fixed rate for every track that interpolates, the last key at the end exactly. Tracks of steps keep their keys. A rate of zero or less raises `A resample takes a positive number of frames per second, while it was given <rate>.`, and a rate that would make more than 16777216 keys in a track raises `A resample of the "<property>" track of "<target>" at <rate> frames per second would make more than 16777216 keys.`.

### clip:optimized(tolerance)

Returns the clip with the fewest keys of each step or linear track that bring back every key within `tolerance`, in the units of the track and in radians for rotations. A cubic spline or Bezier track keeps its keys unless every key holds the same value with flat tangents or handles, which leaves one key. A negative tolerance raises `An optimization takes a tolerance of zero or more, while it was given <tolerance>.`.

### clip:compressed(tolerance)

Returns the clip optimized within half the tolerance, with the values of each track that interpolates numbers by steps, lines or cubic splines in 16-bit steps of its range where they stay within the other half. Tracks of booleans, strings and Bezier curves, and tracks whose range is too large for steps that fine, keep their floats.

```lua
local animation3d = require('haylen.animation3d')
local gltf = require('haylen.gltf')

local document = gltf.read('models/robot.glb')
local clip = animation3d.clipFromGltf(document, document.animations[1]):resampled(30)
local small = clip:compressed(0.001)
print(clip.memorySize, small.memorySize, small.tracks[1].storage)
```

### clip:toAdditive(reference, options)

Returns the clip relative to the pose of `reference` at the time `time` of the optional table `options`, `0` by default, which [`pose:sampleAdditive`](#posesampleadditiveclip-time-options) adds over another pose, whose other keys raise `Unknown option "<key>".`. Positions and other values become their difference to the reference, scales their ratio and rotations the turn from the reference, while tracks of booleans and strings stay as they are. A track that the reference lacks raises `The reference clip "<name>" has no "<property>" track of "<target>", which the additive clip of "<name>" needs.`, and a reference scale of zero raises `The "scale" track of "<target>" cannot become relative to a reference scale of zero.`.

```lua
local animation3d = require('haylen.animation3d')
local gltf = require('haylen.gltf')

local document = gltf.read('models/robot.glb')
local idle = animation3d.clipFromGltf(document, document.animations[1])
local wave = animation3d.clipFromGltf(document, document.animations[2]):toAdditive(idle)
```

### clip:retargeted(from, to, options)

Returns the clip moved from the skeleton of the [`BoneMap3D`](#bonemap3d) `from` to the skeleton of the bone map `to`, as the guide [Retargeting](../3d/animation.md#retargeting) explains. Each bone of `to` turns in the space of the body as the bone of `from` of the same bone of the profile turns, measured from the pose of the profile, so skeletons whose rest poses, bone axes, sizes and facings differ move alike. The hips move by the change of their place, scaled by the height of the hips over the feet, the other bones keep the lengths of `to`, and scales carry over as a ratio to the rest scale. The new tracks hold keys at a fixed rate, the tracks that move no bone of the skeleton of `from`, such as a light, stay as they are, and the events carry over. The optional table `options` takes:

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `framesPerSecond` | number | `30` | The keys of each bone in a second, above 0. |
| `ignoredBones` | list of strings | `{}` | The bones of the skeleton of `from`, by name, whose motion stays behind, such as the fingers of a clip for a skeleton without them. |

Other keys raise `Unknown option "<key>".`. A clip that moves a bone that the maps do not cover fails with a sentence that names the bone, so no motion is lost without a word: a bone of `from` that the map leaves out, other than a bone above the hips, whose motion reaches the hips, and a bone of the profile that `to` lacks with no mapped bone below it, which would carry its turn.

```lua
local animation3d = require('haylen.animation3d')
local gltf = require('haylen.gltf')

local hero = gltf.read('models/hero.glb')
local robot = gltf.read('models/robot.glb')
local heroMap = animation3d.newBoneMap(animation3d.skeletonFromGltf(hero, hero.skins[1]))
local robotMap = animation3d.newBoneMap(animation3d.skeletonFromGltf(robot, robot.skins[1]), {hips = 'Pelvis', spine = 'Torso', head = 'Head', leftUpperArm = 'Arm.L', leftLowerArm = 'Forearm.L', leftHand = 'Hand.L', rightUpperArm = 'Arm.R', rightLowerArm = 'Forearm.R', rightHand = 'Hand.R', leftUpperLeg = 'Thigh.L', leftLowerLeg = 'Shin.L', leftFoot = 'Foot.L', rightUpperLeg = 'Thigh.R', rightLowerLeg = 'Shin.R', rightFoot = 'Foot.R'})
local run = animation3d.clipFromGltf(hero, hero.animations[1])
local robotRun = run:retargeted(heroMap, robotMap, {ignoredBones = {'leftThumbProximal', 'rightThumbProximal'}})
```

## ClipPlayer3D

A `ClipPlayer3D` plays one clip. Each update moves its time by the seconds times its speed, samples the clip and then reports the events it passed in the order it passed them.

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `clip` | Clip3D | read and write | The clip it plays. Another clip plays from its start, or from its end while the speed is negative, and the one that plays already goes on, so `time = 0` starts it over. |
| `time` | number | read and write | The time in the clip. Setting it moves there without passing the events between, and the next update reports the events at that time. A time outside the clip raises `The time <time> lies outside the clip "<name>", which lasts <duration> seconds.`. |
| `speed` | number | read and write | How fast it plays, negative to play backward. A speed that is not finite raises `The speed of a clip player is a finite number, while it was given <speed>.`. |
| `paused` | boolean | read and write | Whether updates leave it where it stands. |
| `loop` | string | read and write | `'loop'`, `'once'` or `'pingPong'`. |
| `finished` | boolean | read | Whether a player of `'once'` reached the end it plays toward. |
| `elapsed` | number | read | The seconds of the clip that played since it started or since its time was set, from that time on, which keep growing past the ends of the clip. |
| `share` | number | read | The share of one pass of the clip that its time reached, from 0 to 1, or 0 for a clip without length, which another player [follows](#playerfollowshare). |
| `wraps` | number | read | How many times the last update or `player:follow` went from the end of the clip to its start, negative while it played backward, so a measure of how far a walk goes adds one stride for each. |

### animation3d.newClipPlayer(clip, options)

Returns a [`ClipPlayer3D`](#clipplayer3d) of a clip. The optional table `options` takes `loop` (default `'loop'`), `speed` (default `1`), `paused` (default `false`) and `time`, the time to start at, which is the start of the clip, or its end while the speed is negative, without one. Unknown keys raise `Unknown option "<key>".`.

```lua
local animation3d = require('haylen.animation3d')
local gltf = require('haylen.gltf')

local document = gltf.read('models/robot.glb')
local player = animation3d.newClipPlayer(animation3d.clipFromGltf(document, document.animations[1]), {loop = 'pingPong', speed = 0.5})
```

### player:update(dt)

Moves the player by `dt` seconds times its speed, samples its clip and reports what it passed. A player of `'loop'` starts again from the other end, a player of `'once'` stops at the end and reports `'complete'`, and a player of `'pingPong'` turns. An update far longer than the clip reports the events of the last three passes it makes. A negative or infinite step raises `A clip player updates by a finite time step of zero or more seconds, while it was given <dt>.`, and a listener that updates the player it listens to raises `A clip player cannot update from a listener of its own events.`. An error of a listener reaches the caller of `update`.

### player:follow(share)

Moves the player to a share of one pass of its clip, from 0 to 1, by the shorter way, around the ends of a clip that loops, samples the clip and reports what it passed as `update` does, unless the player is paused. So two clips of different lengths keep step, such as a walk and a run whose feet land together. A share outside 0 to 1 raises `A clip player follows a share of a pass from 0 to 1, while it was given <share>.`, and a listener that moves the player it listens to raises `A clip player cannot follow another clip from a listener of its own events.`.

```lua
walk:update(dt)
run:follow(walk.share)
```

### player:value(target, property)

Returns the value of the track of a property of a target as of the last update, in the type that `track:sample` returns, or nil for a track that the clip lacks.

### player:readValues(buffer, first)

Writes the values of every track as of the last update into a `FloatBuffer`, laid out as `clip:sample` writes them, from its value `first` on, `1` by default.

### player:on(event, listener, options)

Listens to `'event'`, which calls the listener with the [event table](animation.md#event-tables) `{name, time, data}` of every event the player passes, or to `'complete'`, which calls it with the table `{name, time}` of the clip once a player of `'once'` reaches its end, and returns a `Connection`. The optional table `options` takes `owner`, and without one the listener takes the default owner. Another event raises `The clip player has no event "<event>". Its events are "event" and "complete".`.

```lua
local animation3d = require('haylen.animation3d')
local gltf = require('haylen.gltf')
local scene = require('haylen.scene')

local document = gltf.read('models/robot.glb')
local player = animation3d.newClipPlayer(animation3d.clipFromGltf(document, document.animations[1]), {loop = 'once'})

scene.push({
    enter = function(self)
        player:on('event', function(event) print(event.name, event.time) end, {owner = self})
        player:on('complete', function() print('The clip ended.') end, {owner = self})
    end,
    update = function(self, dt)
        player:update(dt)
    end,
})
```

## Timeline3D

A `Timeline3D` is a sequence of a cinema scene over the nodes under a root: the segments of the clips that the animators of nodes show, the cuts between camera nodes, the segments of the sounds of nodes, the events at moments of the sequence and the keys of properties of nodes and of their components. Every player of it shares it. The [timelines guide](../3d/animation.md#timelines) explains how a player shows it.

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `name` | string | read | The name of the sequence, `''` without one, which the `'complete'` event of its players carries. |
| `duration` | number | read | The length of the sequence in seconds. |
| `clips` | list | read | The tables `{node, segments}` of the nodes whose animators show clips, each segment with every value it holds. |
| `cameras` | list | read | The cuts to camera nodes. |
| `sounds` | list | read | The segments of sounds, whose `sound` is nil for one that names none. |
| `events` | list | read | The events in order of their times, whose `data` is nil for one without any. |
| `properties` | list | read | The tables `{node, property, keys}` of the properties that keys move, each key with every value it holds. |

The lists hold the entries in the form that [`animation3d.newTimeline`](#animation3dnewtimelinedescription) takes them, and each read makes new tables, so a tool changes what it read and makes a new sequence of it, or hands it to [`timeline:replace`](#timelinereplacedescription), while the sequence stays as it is until then.

### animation3d.newTimeline(description)

Returns a [`Timeline3D`](#timeline3d) of a description table, or of the `.timeline` file of a package path, which loads as the asset type `timeline3d` and which every load of the file shares. A changed file reloads in place, and its players move to it at the time they reached, while a player whose root node is gone shows nothing any more. The description takes these keys, and a node is a path of names under the root of a player, such as `'hero/sword'`, or `''` for the root itself:

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `name` | string | `''` | The name of the sequence. |
| `duration` | number | Required | The length in seconds, above 0 and up to an hour. |
| `clips` | list | `{}` | One table `{node, segments}` for each node with an animator, whose segments are tables `{start, duration, clip, offset, speed, ease}`: the segment shows the clip of its name from `start` for `duration` seconds, from the time `offset` of the clip (default `0`) at `speed` times the time of the sequence (default `1`), wrapping around the ends of the clip. The segments of a node come in order of their starts and of their ends. A segment that starts before the segment before it ends crossfades from it over their overlap, along the [easing curve](tween.md#easing) `ease` of the segment that comes in (default `'linear'`), and at most two segments of a node overlap at a time. |
| `cameras` | list | `{}` | Tables `{time, node}` of the cuts to camera nodes, in order of their times. |
| `sounds` | list | `{}` | Tables `{start, duration, node, sound, offset}`, in order of their starts: the `sound3d` component of the node plays from the second `offset` of its sound (default `0`), with the sound of the package path `sound` when it names one, while the time plays through the segment. The sounds of one node do not overlap. |
| `events` | list | `{}` | Tables `{time, name, data}` of the events that players report as they pass them. |
| `properties` | list | `{}` | Tables `{node, property, keys}`, where `property` is `'position'`, `'rotation'`, `'scale'` or `'visible'` of the node, or a component type and one of its properties joined by a dot, such as `'sound3d.volume'`. Each key is a table `{time, value, interpolation, ease}` in order of their times: the value takes the kind of the property, a list of three numbers for a position or a scale and of four numbers `x`, `y`, `z` and `w` for a rotation, `interpolation` is `'linear'` (default) or `'step'`, which holds the value until the next key and which the visibility always takes, and `ease` is the [easing curve](tween.md#easing) of the way to the next key (default `'linear'`). One property of a node has one track. |

Every list holds at most 4096 entries. A description that breaks a rule raises a sentence that names the key and what it needs, such as `The item 2 of "segments" of the item 1 of "clips" of "animation3d.newTimeline" starts at 1 seconds, while the segment before it starts at 2 seconds. Put the segments of a node in order of their starts.`.

```lua
local animation3d = require('haylen.animation3d')

local entrance = animation3d.newTimeline({
    name = 'entrance',
    duration = 6,
    clips = {{node = 'hero', segments = {{start = 0, duration = 3, clip = 'walk'}, {start = 2.6, duration = 3.4, clip = 'wave', ease = 'sineInOut'}}}},
    cameras = {{time = 0, node = 'cameras/wide'}, {time = 3, node = 'cameras/close'}},
    sounds = {{start = 0, duration = 3, node = 'hero', sound = 'audio/steps.ogg'}},
    events = {{time = 5.5, name = 'title'}},
    properties = {
        {node = 'door', property = 'rotation', keys = {{time = 1, value = {0, 0, 0, 1}}, {time = 2, value = {0, 0.7071, 0, 0.7071}, ease = 'cubicOut'}}},
        {node = 'lamp', property = 'light3d.intensity', keys = {{time = 0, value = 0}, {time = 2, value = 5}}},
    },
})
```

### timeline:replace(description)

Replaces the whole sequence with the one of a description table, which takes the keys of [`animation3d.newTimeline`](#animation3dnewtimelinedescription). Every player of the sequence goes on with the new one at the time it reached, or at its end when the new one is shorter, and then reports `'cameraCut'` when another camera shows there, so an editor of scenes changes a sequence while it plays. The events and the end that an update passed reach their listeners even when one of them replaces the sequence. A description that breaks a rule raises the sentences of `newTimeline`, and one that a player cannot play, such as a cut to a node that its root lacks, raises the sentence of [`animation3d.newTimelinePlayer`](#animation3dnewtimelineplayertimeline-root-options), and both leave the sequence and its players as they were. A sequence of a `.timeline` file changes for every load of the file, until the file changes or loads again, and the file stays as it is.

```lua
local cameras = entrance.cameras
cameras[2].time = 3.5
entrance:replace({name = entrance.name, duration = entrance.duration, clips = entrance.clips, cameras = cameras, sounds = entrance.sounds, events = entrance.events, properties = entrance.properties})
```

## TimelinePlayer3D

A `TimelinePlayer3D` plays a sequence on the nodes under a root. Each update moves its time by the seconds times its speed and shows the sequence there: every animator of a clip track pauses and shows its segment at that time, or the crossfade of two segments that overlap there, every track of keys writes its property where its value changed, and `camera` is the node of the cut at that time. A sound plays while updates move the time forward through its segment, and one that the time enters past its start, as after a time set or a pause, plays from the matching point. Then the player reports a change of the camera and the events it passed. The app updates the player in the update of its scene, before the animators of the nodes sample their clips, and keeps it while it plays. The sounds that a player plays stop once the garbage collector takes a player that no value holds.

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `timeline` | Timeline3D | read | The sequence it plays. |
| `root` | Node3D | read | The node that the paths of the sequence start from. |
| `time` | number | read and write | The time in the sequence. Setting it shows the sequence there without the events between and stops the sounds that play, as a scrub of a tool does, and the next update plays them from the matching point. A time outside the sequence raises `The time of a timeline player must lie within its timeline, from 0 to <duration> seconds.`. |
| `speed` | number | read and write | How fast it plays, negative to play backward. A speed that is not finite raises `The speed of a timeline player must be a finite number.`. |
| `loop` | string | read and write | `'once'`, `'loop'` or `'pingPong'`. |
| `paused` | boolean | read | Whether updates leave it where it stands, which `play`, `pause` and `stop` change. |
| `finished` | boolean | read | Whether a player of `'once'` reached the end it plays toward. |
| `camera` | Node3D or nil | read | The camera node of the cut at the time, the node of the first cut before it, or nil for a sequence without cuts. |

### animation3d.newTimelinePlayer(timeline, root, options)

Returns a [`TimelinePlayer3D`](#timelineplayer3d) of a sequence on the nodes under the `Node3D` `root`, and shows the sequence at its time. The optional table `options` takes `loop` (default `'once'`), `speed` (default `1`), `paused` (default `false`) and `time` (default `0`). Unknown keys raise `Unknown option "<key>".`. A sequence that names what the root lacks raises one of the [errors](#errors) of timelines.

```lua
local animation3d = require('haylen.animation3d')
local graphics3d = require('haylen.graphics3d')
local nodes3d = require('haylen.nodes3d')
local scene = require('haylen.scene')

scene.push({
    enter = function(self)
        self.stage = nodes3d.tree(scene.world(self)):find('stage')
        self.player = animation3d.newTimelinePlayer(animation3d.newTimeline('cinema/entrance.timeline'), self.stage)
        self.player:on('complete', function() scene.replace(require('scenes.menu')) end, {owner = self})
    end,
    update = function(self, dt)
        self.player:update(dt)
    end,
    render = function(self)
        graphics3d.render(graphics3d.renderWorld(scene.world(self)), graphics3d.camera(self.player.camera:component('camera3d')))
    end,
})
```

### player:update(dt)

Moves the player by `dt` seconds times its speed unless it is paused, shows the sequence and reports what it passed. A player of `'loop'` starts again from the other end, a player of `'once'` stops at the end and reports `'complete'`, and a player of `'pingPong'` turns. A negative or infinite step raises `The time step of a timeline player must be a finite number of zero or more seconds.`, and a listener that updates the player it listens to raises `A listener of a timeline player cannot update the player that called it.`. An error of a listener reaches the caller of `update`.

### player:play(), player:pause() and player:stop()

The method `play` plays on from the time the player holds, or from the start of a sequence of `'once'` that finished. The method `pause` holds the time and stops the sounds that play, which go on from the matching point in the first update after `play`. The method `stop` pauses and moves to the start, or to the end while the speed is negative.

### player:on(event, listener, options)

Listens to `'event'`, which calls the listener with the [event table](animation.md#event-tables) `{name, time, data}` of every event the player passes, to `'complete'`, which calls it with the table `{name, time}` of the sequence once a player of `'once'` reaches its end, or to `'cameraCut'`, which calls it with the table `{name, time, camera}` of the sequence each time an update, a time set, `play`, `stop` or a replaced sequence shows another camera node, and returns a `Connection`. The camera is nil once a replaced sequence has no cuts, and a listener that sets the time hears the cut that it makes once it returned. A new player reports no cut for the camera it starts with, which `camera` holds. The optional table `options` takes `owner`, and without one the listener takes the default owner. Another event raises `The timeline player has no event "<event>". Its events are "event", "complete" and "cameraCut".`.

```lua
player:on('cameraCut', function(cut)
    self.camera = graphics3d.camera(cut.camera:component('camera3d'))
end, {owner = self})
```

## Animator3D

An `Animator3D` is the handle of the `animator3d` component of a 3D node, which plays one of its clips by name in the update phase of the node trees. The tracks of the `position`, `rotation` and `scale` of bones of its skeleton move its pose, over the rest pose of the bones that no clip moves, then its layers go over the pose in order, and the tracks of nodes of its subtree, its own node included, move those nodes, found by their names when the clip starts. The [3D animation guide](../3d/animation.md#animators-on-nodes) explains how it works with the tree. Two handles of one animator compare equal with `==`. An animator joins [`haylen.snapshots`](snapshots.md) as a part with `snapshots.add(name, animator)`, which the [guide](../3d/animation.md#rolling-an-animator-back) explains. Once its component is removed, `valid` is `false` and every other member raises `The node "<path>" holds no "animator3d" component.`.

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `valid` | boolean | read | Whether its node still holds the animator. |
| `clip` | string or nil | read and write | The name of the clip that plays, or that waits until a clip of that name joins the animator, or nil for none. Setting another one plays that clip from its start, the one that plays already goes on, so `time = 0` starts it over, nil stops, and a name of no clip of the animator raises `The animator of "<path>" holds no clip named "<name>". Add the clip to the animator first.`. |
| `crossfading` | boolean | read | Whether a clip fades out under the clip that plays, as [`animator:crossfade`](#animatorcrossfadeclip-options) and the transitions of state graphs start. Setting `clip` ends it. |
| `playing` | boolean | read | Whether a clip plays, which needs the clip that `clip` names. |
| `time` | number | read and write | The time in the clip, as `ClipPlayer3D` has it, or the time the next clip starts at while none plays. |
| `speed` | number | read and write | How fast it plays, negative to play backward. Setting it ends a change that [`animator:fadeSpeed`](#animatorfadespeedspeed-seconds) started. |
| `paused` | boolean | read and write | Whether the time stands still, for the clip, the clips of the layers and their fades. |
| `holding` | boolean | read and write | Whether a clip of `'once'` holds its last pose once it ends, `true` by default, or lets go of the pose there, so the bones it moved go back to the rest pose under the layers, while the nodes of its subtree stay where it left them. |
| `loop` | string | read and write | `'loop'`, `'once'` or `'pingPong'`. Another name raises `The property "loop" of the "animator3d" component takes the name of one of its values.` when set through the component. |
| `finished` | boolean | read | Whether a clip of `'once'` reached the end it plays toward. |
| `elapsed` | number | read | The seconds of the clip that played since it started, as `ClipPlayer3D` counts them, or 0 while no clip plays. |
| `skeleton` | Skeleton3D or nil | read and write | The skeleton that the tracks of bones move, which many animators share. A new skeleton starts a pose at its rest and binds the [skeleton modifiers](#skeletonmodifier3d) to it, and nil takes the pose away. A skeleton that lacks a bone that a modifier names raises the error of that modifier and leaves the skeleton as it was. |
| `modifiers` | list of strings | read | The names of the [skeleton modifiers](#animatoraddmodifiername-description-options), in the order they run. |
| `clips` | list of Clip3D | read | The clips of the animator, in the order they joined it. |
| `layers` | list of strings | read | The names of the [layers](#animatoraddlayername-options), from the lowest to the highest. |
| `blend` | table or nil | read and write | `{node, layers}`, a [blend node of a plugin](../3d/animation.md#tracks-and-blend-nodes-of-plugins) by name and the names of the override layers whose weights it sets in every update, in its order, or nil for none. A blend node that no plugin added raises `No blend node is named "<name>". Add the plugin that provides it to the app.`, a blend without layers raises `The blend of the animator of "<path>" needs at least one layer for the blend node "<name>".`, a layer the animator lacks raises `The blend of the animator of "<path>" names the layer "<layer>", which the animator lacks. Add the layer first.`, a layer named twice raises `The blend of the animator of "<path>" names the layer "<layer>" twice.`, and another key raises `Unknown option "<key>".`. |
| `blendParameter` | Vec2 | read and write | The parameter that the blend node reads, such as the speed of a character in `x`, or a direction in both. A parameter that is not finite raises `The blend parameter of the animator of "<path>" needs finite numbers.`. |
| `rootMotion` | table or nil | read and write | `{bone, vertical, rotation, moveNode}`, the [root motion](../3d/animation.md#root-motion) that takes the walk of the root bone out of the pose, or nil to leave it in the pose. `bone` names the root bone, such as `'hips'`. `vertical`, `false` by default, takes its height out too, `rotation`, `true` by default, takes its turn around up out and turns the node, and `moveNode`, `true` by default, moves the node by the motion, while `false` leaves the node to the app, which reads `rootDelta`. A table without a bone raises `The root motion of the animator of "<path>" needs the name of its root bone, such as "hips".`, a bone that the skeleton lacks raises `The skeleton of the animator of "<path>" has no bone "<bone>", which its root motion names.`, which a new `skeleton` without the bone raises too, and another key raises `Unknown option "<key>".`. |
| `rootDelta` | table | read | `{position, turn, seconds}`, the motion that the root bone carried in the last update: the move as a Vec3 in the space of the parent of the node, sized by the scale of the node, the turn around the up axis of the node in radians, and the seconds of the update. It is all zero without a root motion and while the animator plays nothing. |

### animation3d.animator(component)

Returns the [`Animator3D`](#animator3d) handle of a `Component` of the type `animator3d` of [`haylen.nodes3d`](nodes3d.md), which `node:addComponent('animator3d', properties)` adds. Its properties are `clip` (default `''`, no clip), `time` (default `0`), `speed` (default `1`), `loop` (default `'loop'`), `paused` (default `false`) and `holding` (default `true`), and another property raises `The "animator3d" component has no property "<name>".`. A `clip` that the animator lacks waits until a clip of that name joins it. A component of another type raises `An animator handle needs an "animator3d" component.`.

```lua
local animation3d = require('haylen.animation3d')
local nodes = require('haylen.nodes')
local nodes3d = require('haylen.nodes3d')

local nodesWorld = nodes.newWorld()
local tree = nodes3d.tree(nodesWorld)
local door = tree:add({name = 'Door', children = {{name = 'Hinge'}}})
local animator = animation3d.animator(door:addComponent('animator3d', {clip = 'open', speed = 2}))
```

### animator:addClip(clip)

Adds a clip by its name, and starts it when the animator names it and plays nothing. A clip without a name raises `A clip that joins an animator needs a name, which the animator plays it by.`, a name it holds already raises `The animator of "<path>" holds a clip named "<name>" already.`, and a track that keys a [track of a plugin](../3d/animation.md#tracks-and-blend-nodes-of-plugins) with keys that are no numbers raises `The track of "<target>" in the clip "<clip>" keys the animation track "<track>" with keys of the type "<type>", while a track of a plugin takes one to four numbers.`. A clip that starts at a `time` that was set before and that lies past its end raises `The time <time> lies outside the clip "<name>", which lasts <duration> seconds.`, and the animator stays without it.

### animator:removeClip(name)

Removes the clip of the name, and does nothing without one. The animator stops when it plays that clip, and keeps the name in `clip`, so the clip plays again once a clip of the name joins it. A blend tree of a state graph that plays the clip stops it too, and takes the next clip of the name.

### animator:crossfade(clip, options)

Plays the clip of the name while the clip that plays fades out: it plays on without its events and gives way to the new clip, on the bones of the pose and on the nodes of the subtree, under the layers. The way the animator plays, its `speed`, `loop` and `paused`, carries over to the new clip. The optional table `options` takes:

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `seconds` | number | `0` | The length of the fade, or 0 to play the new clip at once. |
| `curve` | string | `'linear'` | The [easing curve](tween.md#easing) that the share of the new clip grows along. |
| `sync` | boolean | `false` | Whether the clip that fades out keeps step with the new clip, at the same share of one pass, so the feet of a walk and a run stay together. |
| `elapsed` | number | `0` | The seconds of the fade that passed already, from 0 to `seconds`. |
| `time` | number | the start | The time that the new clip starts at, which is its end without one while the speed is negative. |
| `from` | string | the clip that plays | The name of the clip that fades out. |
| `fromTime` | number | the time it reached | The time that the clip that fades out goes on from, which is its start without one for a clip that `from` names. |

A crossfade that starts while another one goes on takes over from the pose that shows, and the clips that fade out already go on fading under it. One that names `from` starts from that clip alone.

A bone, a morph target and a track of a plugin that only one of the clips keys fade between its value and their rest.

A paused animator shows the moment of the crossfade that `elapsed`, `time`, `from` and `fromTime` name, and another call with the same two clips moves that moment without starting the clips again, so an editor scrubs a crossfade as a timeline does.

```lua
animator:crossfade('run', {seconds = 0.25, curve = 'sineInOut', sync = true})
```

A clip that the animator lacks raises the error of `clip`, seconds below zero raise `A crossfade lasts a finite number of seconds from zero, while it was given <seconds>.`, elapsed seconds outside the fade raise `The seconds of a crossfade that passed already must be from 0 to its <seconds> seconds, while it was given <elapsed>.`, a time outside its clip raises `The time <time> lies outside the clip "<clip>", which lasts <duration> seconds.`, and an unknown option raises `Unknown option "<key>".`.

### animator:fadeSpeed(speed, seconds)

Moves the `speed` to `speed` evenly over `seconds` of updates, or at once without `seconds`, so a walk slows to a stop or turns to play backward without a jump. The clips that start while the speed changes take it on, and a paused animator or one that plays no clip holds it. A speed that is not finite raises `The speed of the animator of "<path>" is a finite number, while it was given <speed>.`, and seconds below zero raise `The speed of the animator of "<path>" changes over a finite number of seconds from zero, while it was given <seconds>.`.

```lua
animator:fadeSpeed(0, 0.4)
```

### animator:addLayer(name, options)

Adds a layer over the clip of the animator and the layers it holds, which plays a clip of the animator of its own from its start and puts it over the bones of the skeleton by its weight, as the [layers](../3d/animation.md#layers-of-an-animator) of the guide explain. Layers move bones alone, while the tracks of nodes follow the clip of the animator. The table `options` takes:

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `clip` | string | required | The name of a clip of the animator. |
| `mode` | string | `'override'` | `'override'` moves each bone toward the clip by the weight, and `'additive'` adds a clip that [`clip:toAdditive`](#cliptoadditivereference-options) made, as a wave over a walk. |
| `weight` | number | `1` | How much of the layer shows, from 0 to 1. A layer at weight 0 plays on without its events, so a clip that is blended to nothing starts no sound of a step, and still reports the end of a clip of `'once'`. |
| `mask` | table | every bone | The bones that the layer moves by their names, each with a weight from 0 to 1 that multiplies `weight`, such as `{RightArm = 1, RightHand = 1}`. A bone that the mask leaves out keeps what the layers under it wrote. |
| `loop` | string | `'loop'` | `'loop'`, `'once'` or `'pingPong'`. |
| `speed` | number | `1` | How fast the clip of the layer plays, negative to play it backward. |
| `sync` | boolean | `false` | Whether the clip of the layer keeps step with the clip of the animator, at the same share of one pass in every update, so a run layer over a walk keeps the feet of both in step whatever their lengths. |
| `holding` | boolean | `true` | Whether a clip of `'once'` holds its last pose once it ends, or leaves the bones it moved to the layers under it. |

An empty name raises `A layer of the animator of "<path>" needs a name, which the animator finds it by.`, a name it holds already raises `The animator of "<path>" holds a layer named "<name>" already.`, a clip it lacks raises `The animator of "<path>" holds no clip named "<clip>" for the layer "<name>". Add the clip to the animator first.`, a weight outside 0 to 1 raises `The weight of the layer "<name>" must be from 0 to 1, while it was given <weight>.`, a mask that is no table of numbers by names raises `The mask of a layer is a table of the weights of bones by their names, such as {Spine = 1, Neck = 0.5}.`, a weight of the mask outside 0 to 1 raises `The weight of the bone "<bone>" in the mask of the layer "<name>" must be from 0 to 1, while it was given <weight>.`, a bone that the skeleton lacks raises `The skeleton of the animator of "<path>" has no bone "<bone>", which the mask of the layer "<name>" names.`, and a later `skeleton` without that bone raises the same. A removed clip stops the layers that play it until a clip of the name joins the animator again, and a clone of the node keeps the layers. The layers are no properties of the component, so a loaded animator gets them from the app again. A frame that plays the same layers allocates nothing.

```lua
local walk = animation3d.clipFromGltf(document, document.animations[1])
local wave = animation3d.clipFromGltf(document, document.animations[2]):toAdditive(walk):renamed('wave')
animator:addClip(walk)
animator:addClip(wave)
animator.clip = walk.name
animator:addLayer('wave', {clip = 'wave', mode = 'additive', weight = 0, mask = {RightArm = 1, RightHand = 1}})
animator:fadeLayer('wave', 1, 0.3)
```

### animator:removeLayer(name)

Removes the layer of the name, and does nothing without one. A layer that the `blend` names raises `The blend node "<name>" of the animator of "<path>" blends the layer "<layer>". Take the blend away before the layer.`.

### animator:layerWeight(name)

Returns the weight of the layer of the name as of the last update. A name of no layer raises `The animator of "<path>" holds no layer named "<name>".`.

### animator:fadeLayer(name, weight, seconds)

Moves the weight of the layer of the name to `weight` evenly over `seconds` of updates, or at once without `seconds`, so a layer comes in and goes out without a jump. The `blend` sets the weights of the layers it names in every update instead. A name of no layer raises the error of `animator:layerWeight`, a weight outside 0 to 1 raises `The weight of the layer "<name>" must be from 0 to 1, while it was given <weight>.`, and seconds below zero raise `The layer "<name>" fades over a finite number of seconds from zero, while it was given <seconds>.`.

### animator:addScriptNode(name, options, listenerOptions)

Adds a script node of the name, which blends override layers of the animator by the weights that a function returns, and returns its `Connection`. The node ends with its connection, with the owner of `listenerOptions`, `{owner = owner}`, or without one with the default owner, or with the animator handle when there is none, and with the animator. The [3D animation guide](../3d/animation.md#script-nodes) explains how the weights blend and what a node costs.

| Option | Type | Meaning |
| --- | --- | --- |
| `inputs` | list of strings | The names of the layers that the node blends, each an override layer of the animator. |
| `evaluate` | function | Called as `evaluate(animator, dt)` once in every frame before the animators sample their clips, with the seconds of the frame. It returns a list of one weight for each input, each a number of 0 or more and not all 0, or, for two inputs, one number from 0 to 1, the share of the second input. |

```lua
local gait = animator:addScriptNode('gait', {
    inputs = {'walk', 'run'},
    evaluate = function(animator, dt)
        return math.min(character.speed / 6, 1)
    end,
}, {owner = self})
```

A name that is empty raises `A script node of an animator needs a name.`, a node without inputs raises `The script node "<name>" needs at least one input, the name of a layer of its animator.`, a missing function raises `The script node "<name>" needs the option "evaluate", a function that returns its weights.`, an input of no layer raises `The script node "<name>" weighs the layer "<layer>", which its animator lacks. Add the layer before the node.`, an additive layer raises `The script node "<name>" blends the layer "<layer>", which adds to the pose. A script node blends only layers that override it.`, an input named twice raises `The script node "<name>" names the layer "<layer>" twice.`, and an unknown option raises `Unknown option "<key>".`.

A result of the wrong shape stops the app with `The script node "<name>" returned no weights. Return a list of <count> numbers, one for each input.`, or for two inputs `The script node "<name>" returned no weight. Return a list of 2 numbers, one for each input, or one number from 0 to 1, the share of the second input.`, and keeps the weights of the frame before. A weight below 0 or not finite stops it with `The script node "<name>" wrote the weight <weight>, which is not a finite number of 0 or more.`, and weights that are all 0 with `The script node "<name>" wrote weights that are all 0. Give at least one input a weight above 0.`.

### animator:addModifier(name, description, options)

Adds a [skeleton modifier](#skeletonmodifier3d) of the name after the modifiers that the animator holds and returns it. The modifier moves the pose once the clip, the layers and the blend wrote it, as the [skeleton modifiers](../3d/animation.md#skeleton-modifiers) of the guide explain, and the next modifier starts from what it left. The table `description` names the `kind` of the modifier with the keys of that kind, which the [kinds](#kinds-of-skeleton-modifiers) list, in plain values, so a vector is a list of numbers such as `{0, 0, 1}`. In place of the table, `description` takes a `SkeletonModifier3D` that another part of the API made, such as the [`modifier` of a ragdoll](physics3d.md#ragdoll3d-properties), which keeps its target unless `options` names one. The optional table `options` takes:

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `weight` | number | `1` | How much of what the modifier writes shows over the pose before it, from 0 to 1. |
| `target` | Node3D, Vec3, Transform3D or nil | nil | Where the modifier reaches, looks or copies from, as the `target` of [`SkeletonModifier3D`](#skeletonmodifier3d) takes it. |

```lua
local leftLeg = animator:addModifier('leftLeg', {kind = 'twoBone', upper = 'LeftUpLeg', middle = 'LeftLeg', ['end'] = 'LeftFoot', pole = {0, 0, 1}}, {target = leftStep})
local look = animator:addModifier('look', {kind = 'lookAt', bones = {'Spine2', 'Neck', 'Head'}, maxAngle = 1.2}, {target = camera, weight = 0.8})
```

A kind that nothing added raises `The key "kind" of the table of "animator:addModifier" names no kind of skeleton modifier. The kinds are <kinds>.`, a key that the kind does not take raises a sentence that names it and the keys it takes, a bone that the skeleton lacks raises the sentence of the kind that names it, an empty name raises `A skeleton modifier of the animator of "<path>" needs a name.`, a name it holds already raises `The animator of "<path>" holds a skeleton modifier named "<name>" already. Give the modifier another name.`, a weight outside 0 to 1 raises `The weight of the skeleton modifier "<name>" must be from 0 to 1, while it was given <weight>.`, and an unknown option raises `Unknown option "<key>".`. The modifiers are no properties of the component, so a loaded animator or a clone of its node gets them from the app again.

### animator:removeModifier(name)

Removes the modifier of the name, and does nothing without one. Once the last modifier leaves, the pose is again what the clips wrote.

### animator:modifier(name)

Returns the [`SkeletonModifier3D`](#skeletonmodifier3d) of the name, or nil without one.

### animator:modifierWeight(name)

Returns the weight of the modifier of the name as of the last update. A name of no modifier raises `The animator of "<path>" holds no skeleton modifier named "<name>".`.

### animator:fadeModifier(name, weight, seconds)

Moves the weight of the modifier of the name to `weight` evenly over `seconds` of updates, or at once without `seconds`, so a foot leaves the ground in a jump without a jump of the pose. A name of no modifier raises the error of `animator:modifierWeight`, a weight outside 0 to 1 raises `The weight of the skeleton modifier "<name>" must be from 0 to 1, while it was given <weight>.`, and seconds below zero raise `The skeleton modifier "<name>" fades over a finite number of seconds from zero, while it was given <seconds>.`.

```lua
animator:fadeModifier('leftLeg', 0, 0.15)
```

### animator:value(target, property)

Returns the value of the track of a property of a target as of the last update, in the type that `track:sample` returns, or nil while no clip plays or for a track that the clip lacks. It reads the tracks that move nothing by themselves, such as the intensity of a light.

### animator:modelMatrix(bone)

Returns the `Mat4` of a bone of the pose in the space of the skeleton as of the last update, by its name or by its place counted from 1. An animator without a skeleton raises `The animator has no skeleton, so it has no pose. Give it one with "skeleton" first.`.

### animator:morphWeights(node)

Returns the morph weights that the `weights` tracks of the playing clip, mixed with the clip that fades out, gave a `Node3D` of the subtree of the animator in the last update, one number for each morph target, or an empty list for a node that no track of weights keys. The `mesh3d` component of the node takes these weights before the frame draws.

### animator:on(event, listener, options)

Listens to `'event'`, which calls the listener with the [event table](animation.md#event-tables) `{name, time, data}` of every event the clip passes, or to `'complete'`, which calls it with the table `{name, time}` of the clip once a clip of `'once'` reaches its end, and returns a `Connection`. The listeners run once the update phase of the frame ends, after every animator moved. The optional table `options` takes `owner`, and without one the listener takes the default owner. Another event raises `The animator has no event "<event>". Its events are "event" and "complete".`.

```lua
local animation3d = require('haylen.animation3d')
local gltf = require('haylen.gltf')
local nodes3d = require('haylen.nodes3d')
local scene = require('haylen.scene')

local document = gltf.read('models/robot.glb')
local skeleton = animation3d.skeletonFromGltf(document, document.skins[1])
local tree, robot, animator

scene.push({
    enter = function(self)
        tree = nodes3d.tree(scene.world(self))
        robot = tree:add({name = 'Robot'})
        animator = animation3d.animator(robot:addComponent('animator3d', {clip = 'wave', loop = 'once'}))
        animator.skeleton = skeleton
        for _, clip in ipairs(animation3d.clipsFromGltf(document)) do
            animator:addClip(clip)
        end
        animator:on('complete', function() print(animator:modelMatrix('Hand'):translation()) end, {owner = self})
    end,
})
```

A [state graph](animation.md#stategraph) plays its states on an animator with `graph:newPlayer(animator)`. Its clips crossfade by the `fade` of each transition: the clip of the state before plays on without its events and gives way to the new clip over the fade, under the layers of the animator.

## SkeletonModifier3D

A `SkeletonModifier3D` is a step of procedural animation that moves the bones of the pose of an animator after its clips wrote it, such as a solver of inverse kinematics, a look at a target or a constraint, which [`animator:addModifier`](#animatoraddmodifiername-description-options) makes from a description and returns. The [3D animation guide](../3d/animation.md#skeleton-modifiers) explains the order, the weights and the space of the skeleton. Two handles of one modifier compare equal with `==`.

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `target` | Node3D, Transform3D or nil | read and write | Where the modifier reaches, looks or copies from. A node places the target at every update while it lives, and a Vec3 or a Transform3D is a place in the world that the app moves. It reads as its node while the node lives, or else as its transform, which is the origin without a target. Another value raises `The target of a skeleton modifier is a node, a position or a transform in the world, or nil for none.`. |
| `moving` | boolean | read | Whether the modifier still moves the pose without a change of the clips or of its target, as a limit of speed that catches up does, so an app that redraws on change draws its next frame. |

### Kinds of skeleton modifiers

Each kind takes `kind` and the keys of its row, where a bone is named by its name and a joint limit is a table `{cone, minTwist, maxTwist}` in radians, the swing from the rest pose and the twist around the bone, every turn by default.

| Kind | Keys | What it does |
| --- | --- | --- |
| `twoBone` | `upper`, `middle`, `end`, `pole` (a direction in the space of the skeleton, none by default), `matchRotation` (`false`) | Bends a limb of two bones, such as a leg or an arm, so its end reaches the target, with the middle joint toward the pole, and turns the end bone as the target turns with `matchRotation`. A target out of reach straightens the limb toward it. |
| `ccd` | `root`, `tip`, `iterations` (`10`, from 1 to 1000), `tolerance` (`0.001` meters), `pole` (a direction in the space of the skeleton, none by default), `limits` (a table of joint limits by bone) | Turns each joint of the chain from `root` to `tip` in turn toward the target, within the limits of its joints, for tails, tentacles and spines. The joints bend toward the `pole`. Without it they keep the bend of the pose, and a chain that lies straight stays straight when its target lies on its line. |
| `fabrik` | `root`, `tip`, `iterations` (`10`, from 1 to 1000), `tolerance` (`0.001` meters), `pole` (a direction in the space of the skeleton, none by default) | Moves the joints of the chain back and forth toward the target and the root, keeping the length of every bone, for long chains that reach smoothly. The `pole` works as in `ccd`. |
| `jacobian` | `root`, `tip`, `iterations` (`20`, from 1 to 1000), `tolerance` (`0.001` meters), `damping` (`0.1` meters, at least `0.01`), `pole` (a direction in the space of the skeleton, none by default), `limits` (a table of joint limits by bone) | Turns every joint of the chain at once by its share of each step toward the target, by damped least squares, so the whole chain bends together within the limits of its joints, such as a spine. A larger `damping` reaches more slowly and stays calmer where the chain lies straight. The `pole` works as in `ccd`. |
| `spline` | `root`, `tip` | Lays the chain on a smooth curve from its root to the target, which leaves the root along the first bone and arrives at the target as the chain ends at rest, turned by the rotation of the target. Each joint sits on the curve a bone's length from the one above it, and a chain longer than the curve goes on past the target, for tails and tentacles. |
| `springBones` | `chains` (a list of `{root, tip}`), `stiffness` (`50` per second squared), `damping` (`5` per second), `gravity` (`{0, 0, 0}` meters per second squared), `radius` (`0.02` meters), `colliders` (a list of `{bone, radius, offset, end}`, a sphere of `radius` (`0.05` meters) at `offset` in the space of the bone, or a capsule from `offset` to `end`) | Lets each chain swing as springs in the world, such as hair, a tail or the folds of clothes: the joints lag behind as the character moves, sway back toward the pose of the clips by `stiffness`, calm down by `damping`, fall by `gravity` and stay out of the colliders by `radius`. The swing outlives updates, so the modifier is `moving` while it swings, the snapshots keep it and `modifier:reset()` forgets it, as after the character jumps to another place. |
| `footPlacement` | `legs` (a list of `{upper, middle, end, pole}`, the keys of `twoBone`, whose `end` is the foot), `hips` (none), `height` (`0.5` meters), `depth` (`0.5` meters), `smoothing` (`0.1` seconds), `alignToGround` (`true`), `ground` (a list of names of [categories](physics3d.md), every category by default) | Stands each foot on the ground under it, which a ray down from `height` above the foot to `depth` below it finds among the bodies of the 3D physics world of the tree, or of the ground that a plugin provides, such as steps and slopes that the clips know nothing of. Each leg reaches its foot raised or lowered by the ground with the foot turned to lie on it with `alignToGround`, the `hips` drop as far as the lowest foot needs, and the feet and the hips ease to their places over `smoothing`. A foot without ground under it keeps the place of the clips, and the modifier is `moving` while the feet still ease. |
| `trackedHand` | `hand` (`'left'` or `'right'`), `bones` (a table of names of bones by the names of the [joints of a hand](xr.md), which names `wrist` and any joint before the tips), `up` (`{0, 1, 0}`), `arm` (`{upper, middle, pole}`, none by default) | Moves the hand of an avatar as the session of XR that runs tracks that hand of the person: each mapped bone points toward the next joint of its finger, with the back of the hand where the person has it, and the wrist goes where the person holds it, reached by the arm when `arm` names it. `up` is the direction the back of the hand faces in the rest pose of the skeleton, up for a hand that lies flat with its palm down. The target is the node that places the space of the session in the world, such as the origin of the rig, and an untracked hand leaves the pose of the clips. |
| `trackedBody` | `bones` (a table of names of bones by the names of the [joints of a body](xr.md)), `forward` (`{0, 0, 1}`), `up` (`{0, 1, 0}`), `scale` (`1`), `move` (`true`), `minConfidence` (`0`) | Moves the body of an avatar as the session of XR that runs tracks the body of the person: each mapped bone turns as the person turned the joint from the pose of a T, and the hips go where the person is with `move`, their place times `scale`, the height of the avatar in heights of the person. `forward` and `up` are the way that the avatar looks and the way up in its rest pose, in the space of the skeleton, whose arms may hang at any angle. A joint below `minConfidence` or without tracking leaves its bone to the clips, such as legs that walk under a tracked upper body. The target is the node that places the space of the session in the world, and an untracked body leaves the whole pose. |
| `trackedFace` | `drives` (a list of `{expression, bone, axis, angle, offset}`, with `axis` `{1, 0, 0}`, `angle` `0` radians and `offset` `{0, 0, 0}` meters by default), `head` (none), `forward` (`{0, 0, 1}`), `up` (`{0, 1, 0}`), `minConfidence` (`0`) | Moves the bones of the face of an avatar as the session of XR that runs tracks the face of the person: each drive turns its bone by `angle` around `axis` and shifts it by `offset`, both in the space of the skeleton at rest, by the weight of its [expression](#animation3dfaceexpressions), over the pose of the clips, and the bone `head` turns with the head of the person. A half of the face below `minConfidence` leaves its bones to the clips. It needs a drive or a `head`, and its target is the one of `trackedBody`. |
| `lookAt` | `bones`, `source` (the last bone), `forward` (`{0, 0, 1}`), `maxAngle` (`pi`) | Turns the bones of the list, from the highest, so the `forward` of `source`, a direction in the space of the skeleton at rest, points at the target, each bone taking an equal share of what is left, and never turns past `maxAngle`. It aims a weapon with a hand as its source as well as it turns a head. |
| `copyTransform` | `bone`, `source` (the target), `position` (`true`), `rotation` (`true`), `scale` (`false`) | Gives the bone the transform of the source bone, or of the target, in the space of the skeleton, such as a weapon held in either hand. With `rotation` the bone faces where the source shows, also where a negative scale mirrors either of them. |
| `convertTransform` | `source`, `bone`, `from`, `to`, each channel `{part, axis, min, max}` with `part` of `'position'`, `'rotation'` or `'scale'` and `axis` of `'x'`, `'y'` or `'z'` | Measures a part of the source from its rest, maps the range of `from` onto the range of `to` and sets that part of the bone from its rest, such as a gauge that turns as a lever moves. |
| `limitRotation` | `bones` (a table of joint limits by bone) | Keeps each bone within its swing and twist from its rest. |
| `limitAngularVelocity` | `bones`, `maxSpeed` (`2 pi` radians per second) | Turns each bone toward its pose no faster than the speed, so a sudden change of the clips or the target eases in. |
| `twistDistribution` | `source`, `bones`, `shares` (evenly up to the source), `unwindSource` (`false`) | Spreads the twist of the source around its length over the bones, each by its share, such as a forearm that takes the twist of the wrist, and takes the twist out of the source with `unwindSource`. |

### animation3d.addModifierKind(name, factory, options)

Adds a kind of skeleton modifier of the name and returns its `Connection`. The function `factory` receives the description of `animator:addModifier` as a table and returns the table of the modifier, whose function `apply(pose)` moves a [`ModifierPose3D`](#modifierpose3d) in every update, and whose optional functions `reset()` and `moving()` forget what the modifier kept and tell whether it still moves. The functions are called without the table, so they reach what they keep as upvalues. A modifier finds its bones by name in `apply`. The kind ends with its connection, with the owner of the optional table `options`, `{owner = owner}`, or without one with the default owner, and its modifiers then move nothing.

```lua
local animation3d = require('haylen.animation3d')

animation3d.addModifierKind('hover', function(description)
    local time = 0
    return {
        apply = function(pose)
            time = time + pose.deltaSeconds
            local hips = pose:modelTransform(description.bone)
            hips.y = hips.y + math.sin(time * 2) * 0.05
            pose:setModelTransform(description.bone, hips)
        end,
        reset = function() time = 0 end,
    }
end)
animator:addModifier('hover', {kind = 'hover', bone = 'Hips'})
```

A name of a kind that exists raises `The kind of skeleton modifier "<name>" exists already. Give the kind another name.`, a factory that returns no table raises `The function of the kind of skeleton modifier "<name>" returned no modifier. Return a table with the function "apply".`, a table without `apply` raises `The modifier that the kind of skeleton modifier "<name>" made needs the function "apply".`, and a `reset` or `moving` that is no function raises `The field "<field>" of the modifier that the kind of skeleton modifier "<name>" made needs a function or nil.`. An error of `apply` stops the app with its message and gives the pose back as the clips wrote it last.

### animation3d.modifierKinds()

Returns the names of the kinds of skeleton modifiers, the built-in kinds and those that plugins and scripts added, in the order of their names.

### modifier:reset()

Forgets what the modifier kept from the updates before, so the next update starts from the pose as it is, as after a character jumps to another place. The animator does it by itself once its node was off, or scaled to nothing, and is back.

## ModifierPose3D

A `ModifierPose3D` is the pose that the `apply` function of a [kind of a script](#animation3daddmodifierkindname-factory-options) moves in one update. It is the pose of the animator as the modifiers before left it, and it works only while the call runs, so a pose that a script keeps raises `The pose of a skeleton modifier moves only while its "apply" function runs. Use the pose that each call receives.`. A bone is its name or its place counted from 1, and a name that the skeleton lacks raises `The skeleton has no bone "<name>".`. The space of the skeleton is the space of the node of the animator.

| Property | Type | Meaning |
| --- | --- | --- |
| `boneCount` | integer | The bones of the skeleton. |
| `deltaSeconds` | number | The seconds of the update. |
| `world` | Transform3D | The transform that takes the space of the skeleton into the world. |
| `target` | Transform3D | The target of the modifier in the space of the skeleton. |

### Methods of a modifier pose

| Method | Returns |
| --- | --- |
| `pose:findBone(name)` | The place of the bone counted from 1, or nil. |
| `pose:transform(bone)` | The local `Transform3D` of the bone, under its parent. |
| `pose:setTransform(bone, transform)` | Nothing, and sets the local transform of the bone. |
| `pose:modelTransform(bone)` | The `Transform3D` of the bone in the space of the skeleton. |
| `pose:setModelTransform(bone, transform)` | Nothing, and sets the local transform of the bone so its transform in the space of the skeleton becomes `transform`, under its parent as it is. |
| `pose:rotateModel(bone, rotation)` | Nothing, and turns the bone around its own position by a `Quat` in the space of the skeleton, so the bones under it follow. |
| `pose:boneAxis(bone)` | The direction in the space of the bone toward its first child at rest, which joints twist around, or its y axis without a child away from it. |
| `pose:castGround(ray, categories)` | The hit `{point, normal}` in the world of the `Ray3D` `ray` on the ground under the animator closest to its start, among the bodies of the list of names of [categories](physics3d.md) or of every category without one, or nil without a hit, outside a tree of nodes and while no plugin provides the ground. The ray follows the rules of the rays of [`world:raycast`](physics3d.md#worldraycastray-filter), and a name that the app lacks raises the error of the categories of `haylen.physics3d`. |

## AnimatorGroup3D

An `AnimatorGroup3D` holds animators that the app controls together, such as the dancers of a crowd or the parts of a machine. The clip, the pause, the speed, its changes, the loop mode, the holding of the last pose and the time that the group sets reach each of its animators at once. An animator that joins takes what the group set, and joins the clip of the group at the time of the first animator that plays it, so it moves in step. An animator whose component is gone leaves the group.

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `animators` | list of Animator3D | read | The animators of the group, in the order they joined it. |
| `clip` | string or nil | read and write | The clip that the group plays by name, or nil until it plays one. Setting another one plays that clip from its start on every animator, the one that the group plays already goes on, so `time = 0` starts it over, and a name that an animator lacks raises `An animator of the group holds no clip named "<name>". Add the clip to every animator of the group first.` before any animator changes. |
| `paused` | boolean or nil | read and write | Whether the animators hold their time, or nil until the group sets it. |
| `speed` | number or nil | read and write | The speed of every animator, or nil until the group sets it. A speed that is not finite raises `The speed of an animator group is a finite number.`. |
| `loop` | string or nil | read and write | `'loop'`, `'once'` or `'pingPong'` for every animator, or nil until the group sets it. |
| `holding` | boolean or nil | read and write | Whether a clip of `'once'` of every animator holds its last pose once it ends, or nil until the group sets it. |
| `time` | number or nil | read and write | The time of the first animator, which the others share while they move in step, or nil for an empty group. Setting it moves every animator, and a time that is not finite, below zero or past the clip of an animator raises `The time of an animator group must lie within the clip of each of its animators, from zero to its duration.`. |

### animation3d.newAnimatorGroup()

Returns an empty [`AnimatorGroup3D`](#animatorgroup3d).

```lua
local animation3d = require('haylen.animation3d')

local band = animation3d.newAnimatorGroup()
for _, musician in ipairs(musicians) do
    band:add(musician)
end
band.clip = 'play'
band:fadeSpeed(1.5, 2)
```

### group:add(animator)

Adds an [`Animator3D`](#animator3d), which takes what the group set first. An animator of the group already raises `The animator is in the group already.`, a handle whose component is gone raises `An animator group takes the handle of an animator whose node still holds it.`, one without the clip of the group raises `The animator holds no clip named "<name>", which the group plays. Add the clip to the animator first.`, and what the animator raises for what the group set, such as a clip it lacks, keeps it out of the group.

### group:remove(animator)

Removes the animator, or does nothing for an animator that is not in the group.

### group:fadeSpeed(speed, seconds)

Moves the speed of every animator to `speed` over `seconds`, as [`animator:fadeSpeed`](#animatorfadespeedspeed-seconds) does, and makes it the speed of the group. A speed that is not finite raises `The speed of an animator group is a finite number.`, and seconds that are not finite or below zero raise `The seconds of a change of speed of an animator group are a finite number from zero.`.

## Skeleton3D

A `Skeleton3D` holds the bones of a character. It never changes once made, and many poses and skins share it.

| Property | Type | Meaning |
| --- | --- | --- |
| `boneCount` | integer | The number of bones. |
| `bones` | list | The bones, each `{name, parent, position, rotation, scale}`, with `parent` counted from 1 and nil for a root. |

### animation3d.newSkeleton(bones)

Returns a [`Skeleton3D`](#skeleton3d) of a list of bones, each `{name, parent, position, rotation, scale}`, whose unknown keys raise `Unknown option "<key>".`. The `name` of each bone is its own, the `parent` is the place of a bone before it in the list, counted from 1, or nil for a root, and the rest pose takes `position` (default `{0, 0, 0}`), `rotation` (default no turn) and `scale` (default `{1, 1, 1}`). A skeleton holds from 1 to 65536 bones.

```lua
local animation3d = require('haylen.animation3d')

local arm = animation3d.newSkeleton({{name = 'Shoulder'}, {name = 'Elbow', parent = 1, position = {0.3, 0, 0}}, {name = 'Wrist', parent = 2, position = {0.25, 0, 0}}})
print(arm.boneCount) -- 3
```

### animation3d.skeletonFromGltf(document, skin)

Without `skin`, it returns one skeleton of the joints of every skin of the document, so the skins of one model, such as a body and its clothes, bend by one pose, and a document without skins raises an error. With `skin`, it returns the [`Skeleton3D`](#skeleton3d) of a skin table of a `GltfDocument3D` of [`haylen.gltf`](gltf.md): the joints of the skin and every node above them, parents first, named after their nodes by the rule of [`animation3d.clipFromGltf`](#animation3dclipfromgltfdocument-animation), with the rest poses of the nodes.

### skeleton:findBone(name)

Returns the place of the bone of a name, counted from 1, or nil.

## BoneMap3D

A `BoneMap3D` gives the bones of a skeleton to the bones of the humanoid profile, which [`clip:retargeted`](#clipretargetedfrom-to-options) reads to move a clip from one humanoid skeleton to another. The profile has 55 bones: the `hips`, `spine`, `chest`, `upperChest`, `neck`, `head`, the eyes and the `jaw`, for each side the shoulder, the upper arm, the lower arm, the hand, the upper leg, the lower leg, the foot, the toes and three bones of each finger, such as `leftShoulder`, `rightLowerLeg` and `leftIndexIntermediate`, where the thumb has `leftThumbMetacarpal`, `leftThumbProximal` and `leftThumbDistal`. The fifteen bones of the hips, the spine, the head, the arms, the hands, the legs and the feet are required. A bone map never changes once made.

| Property | Type | Meaning |
| --- | --- | --- |
| `skeleton` | Skeleton3D | The skeleton it maps. |
| `bones` | table | The name of the bone of the skeleton of each bone of the profile that the map gives, keyed by the name of the bone of the profile, such as `bones.leftHand`. |

### animation3d.newBoneMap(skeleton, bones)

Returns a [`BoneMap3D`](#bonemap3d) of a [`Skeleton3D`](#skeleton3d). The table `bones` pairs the name of each bone of the profile with the name of the bone of the skeleton that plays it, and without it every bone of the profile takes the bone of the skeleton named after it, such as a skeleton whose bones are `hips`, `spine` and `leftUpperArm`.

```lua
local animation3d = require('haylen.animation3d')

local map = animation3d.newBoneMap(skeleton, {hips = 'Pelvis', spine = 'Spine1', chest = 'Spine2', head = 'Head', leftUpperArm = 'UpperArm.L', leftLowerArm = 'LowerArm.L', leftHand = 'Hand.L', rightUpperArm = 'UpperArm.R', rightLowerArm = 'LowerArm.R', rightHand = 'Hand.R', leftUpperLeg = 'Thigh.L', leftLowerLeg = 'Calf.L', leftFoot = 'Foot.L', rightUpperLeg = 'Thigh.R', rightLowerLeg = 'Calf.R', rightFoot = 'Foot.R'})
print(map.bones.leftHand) -- Hand.L
```

### Properties

#### animation3d.humanoidBones

The list of the 55 bones of the profile in order, each `{name, parent, required}`, with the name of the bone of the profile above it in `parent`, nil for the hips, and whether every map needs it in `required`.

## Pose3D

A `Pose3D` holds the local transform of each bone of one character, which clips write, and the matrix of each bone in the space of the skeleton, which skins read. Its methods name a bone by its name or by its place counted from 1, and a bone the skeleton lacks raises `The skeleton has no bone "<name>".` or `The skeleton has <count> bones, counted from 1, so it has no bone <place>.`.

| Property | Type | Meaning |
| --- | --- | --- |
| `skeleton` | Skeleton3D | The skeleton it poses. |

### animation3d.newPose(skeleton)

Returns a [`Pose3D`](#pose3d) of a skeleton at its rest pose.

### pose:sample(clip, time)

Writes the `position`, `rotation` and `scale` of each bone that the clip moves at a time, and leaves the other bones as they are. A track of a bone of another type raises `The "<property>" track of "<bone>" of the clip "<name>" holds <type> values, while the <property> of a bone takes <type> values.`.

### pose:sampleBlend(clip, time, options)

Moves the `position`, `rotation` and `scale` of each bone that the clip moves toward the clip at a time, as an [override layer](../3d/animation.md#layers-of-an-animator) puts a clip over the layers under it, after `pose:sample` wrote the base. The optional table `options` takes the `weight` and the `mask` of [`pose:sampleAdditive`](#posesampleadditiveclip-time-options): each position and scale moves the share of the way to the clip, and each rotation slerps the share of the way. It raises the errors of `pose:sampleAdditive`, binds a clip to the skeleton once and allocates nothing frame after frame.

```lua
pose:sample(walk, time)
pose:sampleBlend(aim, time, {weight = 0.5, mask = {Spine = 1, Neck = 1}})
pose:computeModelMatrices()
```

### pose:sampleAdditive(clip, time, options)

Adds an additive clip, which [`clip:toAdditive`](#cliptoadditivereference-options) makes, at a time over the `position`, `rotation` and `scale` of each bone that the clip moves, as an [additive layer](../3d/animation.md#additive-layers) adds a wave over a walk. The optional table `options` takes:

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `weight` | number | `1` | How much of the clip shows, from 0 to 1: each position adds the weight times the difference, each rotation turns by the turn of the clip slerped from no turn by the weight, and each scale multiplies by the ratio of the clip raised to the weight, where a mirrored axis flips from half the weight on. |
| `mask` | table | every bone | The bones that the clip moves, by their names or their places counted from 1, each with a weight from 0 to 1 that multiplies `weight`, such as `{Spine = 1, Neck = 0.5}`. A bone that the mask leaves out keeps its pose. |

An unknown option raises `Unknown option "<key>".`, a weight outside 0 to 1 raises `The weight of the layer of the clip "<name>" must be from 0 to 1, while it was given <weight>.`, a weight of a mask outside 0 to 1 raises `The weights of the mask of the layer of the clip "<name>" must be from 0 to 1, while one is <weight>.`, a weight of a mask that is no number raises `The weight of the bone "<bone>" in the mask of a layer must be a number from 0 to 1.`, and a bone the skeleton lacks raises the error of a bone above. A pose binds each clip it samples to the skeleton once, so sampling clips frame after frame allocates nothing.

```lua
local walk = animation3d.clipFromGltf(document, document.animations[1])
local wave = animation3d.clipFromGltf(document, document.animations[2]):toAdditive(walk)
pose:sample(walk, time)
pose:sampleAdditive(wave, time, {weight = 0.8, mask = {RightArm = 1, RightHand = 1}})
pose:computeModelMatrices()
```

### pose:setRest()

Puts every bone back at its rest pose.

### pose:transform(bone) and pose:setTransform(bone, transform)

Read and write the local transform of a bone as a `Transform3D` of [`haylen.math`](math.md).

### pose:computeModelMatrices()

Computes the matrix of every bone in the space of the skeleton from the local transforms.

### pose:modelMatrix(bone)

Returns the `Mat4` of a bone in the space of the skeleton as of the last `pose:computeModelMatrices`.

```lua
local animation3d = require('haylen.animation3d')
local gltf = require('haylen.gltf')
local m = require('haylen.math')

local document = gltf.read('models/knight.glb')
local pose = animation3d.newPose(animation3d.skeletonFromGltf(document, document.skins[1]))
pose:sample(animation3d.clipFromGltf(document, document.animations[1]), 0.4)
pose:setTransform('Head', m.transform3d({0, 0.2, 0}, m.fromAxisAngle(m.up(), 0.5)))
pose:computeModelMatrices()
print(pose:modelMatrix('Head'):apply({0, 0, 0}))
```

### pose:writeTransforms(buffer, first)

Sets the local transform of every bone from the [`FloatBuffer`](collections.md#floatbuffer) `buffer`, ten floats for each bone in the order of the skeleton, `x`, `y` and `z` of its position, `x`, `y`, `z` and `w` of its rotation and `x`, `y` and `z` of its scale, from the position `first`, 1 unless the call names another. A rotation is normalized. A buffer too short for the bones raises `A pose takes ten floats for each bone of its skeleton.`, and a value that is not finite raises `The transforms of a pose hold a value that is not finite.` before any bone changes, so a pose that code of the app or a solver computes in bulk reaches the pose in one call.

### pose:readTransforms(buffer, first)

Copies the local transform of every bone into the buffer, in the layout of [`pose:writeTransforms`](#posewritetransformsbuffer-first), with its errors.

```lua
local collections = require('haylen.collections')

local values = collections.newFloatBuffer(pose.skeleton.boneCount * 10)
pose:readTransforms(values)
values[2] = values[2] + 0.1 -- Lifts the first bone by ten centimeters.
pose:writeTransforms(values)
pose:computeModelMatrices()
```

## Skin3D

A `Skin3D` holds the joints that bend a mesh, bones of a skeleton with their inverse bind matrices.

| Property | Type | Meaning |
| --- | --- | --- |
| `jointCount` | integer | The number of joints. |
| `joints` | list | The joints, each `{bone, inverseBindMatrix}`, with `bone` counted from 1. |
| `skeleton` | Skeleton3D | The skeleton whose bones bend it. |

### animation3d.newSkin(skeleton, joints)

Returns a [`Skin3D`](#skin3d) of a skeleton with a list of joints, each `{bone, inverseBindMatrix}`, whose unknown keys raise `Unknown option "<key>".`. The `bone` is the place of a bone of the skeleton counted from 1, and the `inverseBindMatrix` a `Mat4`, the identity by default.

### animation3d.skinFromGltf(document, skin, skeleton)

Returns the [`Skin3D`](#skin3d) of a skin table of a `Document` for the skeleton that `animation3d.skeletonFromGltf` made of it, with an identity for each joint when the skin has no inverse bind matrices.

```lua
local animation3d = require('haylen.animation3d')
local gltf = require('haylen.gltf')

local document = gltf.read('models/knight.glb')
local skeleton = animation3d.skeletonFromGltf(document, document.skins[1])
local skin = animation3d.skinFromGltf(document, document.skins[1], skeleton)
print(skeleton.boneCount, skin.jointCount)
```

### skin:palette(pose, buffer, first)

Writes the palette of a pose of the skeleton of the skin into a `FloatBuffer`, from its value `first` on, `1` by default: twelve floats for each joint, the first three rows of the model matrix of its bone times its inverse bind matrix, as of the last `pose:computeModelMatrices`. A pose of another skeleton raises `The pose belongs to another skeleton than the skin.`, and a buffer without room raises `The palette of <count> joints takes <values> values, while the buffer holds <size> from its first one.`.

### skin:dualQuatPalette(pose, buffer, first)

Writes the palette of a pose as dual quaternions, eight floats for each joint: the real part and then the dual part, each `x, y, z, w`. The rotation of each joint comes from the rotations of the pose, since dual quaternions hold no scale and no mirror. A joint whose inverse bind matrix scales an axis to zero raises `The inverse bind matrix of joint <index> of the skin scales an axis to zero or to infinity, so it holds no rotation for dual quaternion skinning. Skin it with matrices.`.

## SkinWeights3D

`SkinWeights3D` hold the joints and weights of the vertices of a primitive, the same number of influences for each vertex.

| Property | Type | Meaning |
| --- | --- | --- |
| `influenceCount` | integer | The influences of each vertex, 4 or 8. |
| `vertexCount` | integer | The number of vertices. |
| `jointCount` | integer | The joints of the skin that the joints of the vertices name. |

### animation3d.skinWeightsFromGltf(document, mesh, skin, options)

Returns the [`SkinWeights3D`](#skinweights3d) of a primitive of a mesh table of a `Document`, which the skin bends. The optional table `options` takes `primitive`, the place of the primitive in the mesh counted from 1 (default `1`), and `influences`, `4` (the default) or `8`, and other keys raise `Unknown option "<key>".`. Each vertex keeps its largest weights, the joint of the lower index first between equal weights, and they add up to one again.

### weights:readJoints(buffer, first) and weights:readWeights(buffer, first)

Write the joints of every vertex, counted from zero as a shader reads them, or their weights into a `FloatBuffer`, the influences of each vertex one after another.

### weights:skin(pose, skin, positions, skinnedPositions, options)

Bends the positions of the vertices, three floats for each vertex in the float buffer `positions`, into the float buffer `skinnedPositions`, by the palette of a pose as of its last `pose:computeModelMatrices`. The optional table `options` takes `normals` and `skinnedNormals`, float buffers of the normals and of the bent normals, and `dualQuaternions`, which blends dual quaternions instead of matrices (default `false`), and other keys raise `Unknown option "<key>".`. A normal that a joint scaled to zero folds stays zero. A large mesh spreads over the job system.

## PoseBatch3D

A `PoseBatch3D` poses many characters of one skin, each looping a clip at its own time and speed. Its characters are numbered from 1, and removing a character moves the characters after it one place down.

| Property | Type | Meaning |
| --- | --- | --- |
| `count` | integer | The number of characters. |
| `paletteSize` | integer | The floats of the palette of one character, twelve for each joint. |

### animation3d.newPoseBatch(skin)

Returns an empty [`PoseBatch3D`](#posebatch3d) of the characters of a skin.

### batch:add(clip, options)

Adds a character that loops a clip and returns its place. The optional table `options` takes `time` (default `0`) and `speed` (default `1`, negative to play backward), and other keys raise `Unknown option "<key>".`.

### batch:remove(character), batch:setClip(character, clip), batch:setTime(character, time), batch:setSpeed(character, speed) and batch:time(character)

Remove a character, give it another clip, set its time or its speed, and read its time. A place below 1 or past the characters raises `The pose batch holds <count> characters, counted from 1, so it has no character <place>.`.

### batch:setTimes(buffer, first)

Sets the time of every character, one number each from the value `first` of a `FloatBuffer` on, `1` by default.

### batch:update(dt)

Moves the time of every character by `dt` seconds times its speed, wrapped into its clip, poses it and writes its palette, spreading the characters over the job system.

### batch:readPalettes(buffer, first)

Writes the palettes of every character as of the last update into a `FloatBuffer`, the joints of each character one after another, twelve floats each.

### batch:modelMatrix(character, bone)

Returns the `Mat4` of a bone of a character in the space of its skeleton as of the last update, the bone by its name or by its place counted from 1, so a node such as a hat or a sword follows one character of a crowd. A place outside the characters raises the error of `batch:time`.

```lua
local animation3d = require('haylen.animation3d')
local collections = require('haylen.collections')
local gltf = require('haylen.gltf')

local document = gltf.read('models/villager.glb')
local skeleton = animation3d.skeletonFromGltf(document, document.skins[1])
local crowd = animation3d.newPoseBatch(animation3d.skinFromGltf(document, document.skins[1], skeleton))
local walk = animation3d.clipFromGltf(document, document.animations[1])
for index = 1, 100 do
    crowd:add(walk, {time = index * 0.1})
end
crowd:update(1 / 60)
local palettes = collections.newFloatBuffer(crowd.count * crowd.paletteSize)
crowd:readPalettes(palettes)
```

## MorphTargets3D

`MorphTargets3D` hold the morph targets of a mesh, each with the vertices it moves.

| Property | Type | Meaning |
| --- | --- | --- |
| `targetCount` | integer | The number of targets. |
| `vertexCount` | integer | The vertices of the mesh. |
| `names` | list | The name of each target, an empty string for a target without one. |
| `memorySize` | integer | The bytes that the vertices and differences of the targets take. |

### animation3d.newMorphTargets(vertexCount, targets)

Returns [`MorphTargets3D`](#morphtargets3d) of a mesh of `vertexCount` vertices from a list of targets, each `{name, vertices, positions, normals, tangents}`, whose unknown keys raise `Unknown option "<key>".`. The `vertices` are the vertices that the target moves, counted from 1 and growing, and `positions`, `normals` and `tangents`, each optional, hold three numbers for each of them, in a list or a `FloatBuffer`: the difference that the target adds at a weight of one. Each named target needs a name of its own.

### animation3d.morphTargetsFromGltf(document, mesh, options)

Returns the [`MorphTargets3D`](#morphtargets3d) of a primitive of a mesh table of a `Document`, each keeping the vertices it moves, named by the `targetNames` of the `extras` of the mesh when they name every target. A file may give several targets one name, which [`targets:find`](#targetsfindname) then finds the first of. The optional table `options` takes `primitive`, counted from 1 (default `1`), and other keys raise `Unknown option "<key>".`.

### Properties

#### animation3d.faceExpressions

The list of the names of the 52 face blend shapes that face tracking reports, from `'eyeBlinkLeft'` to `'tongueOut'`, which [`targets:find`](#targetsfindname) finds the targets of.

### targets:find(name)

Returns the place of the target of a name, counted from 1, or nil, such as the target of a face expression by its name. A name that several targets of a file share finds the first of them, and `names` lists the others at their places.

### targets:apply(weights, positions, morphedPositions, options)

Writes the base positions of a `FloatBuffer`, three floats for each vertex, plus each target times its weight, into `morphedPositions`. The `weights` are one number for each target in a list or a `FloatBuffer`, and may lie below zero or above one. The optional table `options` takes `normals` with `morphedNormals` and `tangents` with `morphedTangents`, float buffers of three floats for each vertex, which become unit vectors again, and other keys raise `Unknown option "<key>".`. Weights of another count or that are not finite raise `The morph targets take <count> finite weights, one for each target, while <given> weights were given.`.

## Errors

Keys that break the rules of a track raise a sentence that names the track and the rule, such as `The "rotation" track of "Hips" holds a quaternion of length 2 at key 0, while rotations are unit quaternions.`. These errors also happen:

| Message | Cause |
| --- | --- |
| `Unknown option "<key>".` | A table holds a key that its function does not take. |
| `The bones of a bone map name "<name>", which is not a bone of the humanoid profile.` | A key of the `bones` of `animation3d.newBoneMap` is no bone of the profile. |
| `The bones of a bone map pair the name of a bone of the profile, such as "leftHand", with the name of a bone of the skeleton.` | A key or a value of the `bones` of `animation3d.newBoneMap` is not a string. |
| `The bone map gives "<humanoid>" the bone "<bone>", which the skeleton lacks.` | A bone map names a bone that its skeleton lacks. |
| `The bone map gives the bone "<bone>" to both "<humanoid>" and "<humanoid>". Give each bone of the profile a bone of its own.` | Two bones of the profile take one bone. |
| `The bone map lacks "<humanoid>", which every humanoid skeleton needs.` | A required bone of the profile has no bone. |
| `The bone map gives "<humanoid>" the bone "<bone>", which does not stand below the bone "<bone>" of "<humanoid>" in the skeleton.` | A bone stands outside the bone of the nearest bone of the profile above it, such as a left hand under the right arm. |
| `The skeleton of a bone map has its head at its hips, so its body has no up to retarget by.` | `clip:retargeted` takes a skeleton whose head and hips meet. |
| `The skeleton of a bone map has its legs in a line with its spine, so its body has no sides to retarget by.` | `clip:retargeted` takes a skeleton whose legs do not stand apart. |
| `The skeleton of a bone map has its feet at or above its hips, so the motion of the hips has no height to scale by.` | `clip:retargeted` takes a skeleton whose feet are not below its hips. |
| `Retargeting the clip "<name>" needs a number of frames per second above 0, not <rate>.` | The `framesPerSecond` of `clip:retargeted` is not above 0. |
| `Retargeting the clip "<name>" at <rate> frames per second makes more than the <limit> keys that a track holds. Pick a lower rate.` | A long clip at a high rate. |
| `The bone "<bone>" of "ignoredBones" is not a bone of the skeleton of the clip "<name>".` | An ignored bone is no bone of the skeleton of `from`. |
| `The clip "<name>" moves the bone "<bone>", which the bone map of its skeleton leaves out. Map it to a bone of the profile, or leave it out with "ignoredBones".` | The clip moves a bone that the map of `from` leaves out. |
| `The clip "<name>" moves "<humanoid>" with the bone "<bone>", which the bone map of the other skeleton lacks. Map it there, or leave the bone out with "ignoredBones".` | The clip moves a bone of the profile that the map of `to` lacks with no bone below it. |
| `The clip "<name>" holds <track> as a "<type>" track, while a bone takes a "<type>" track there.` | A track of a bone has another type than a position, rotation or scale takes. |
| `The clip "<name>" scales the bone "<bone>", whose rest scale is 0 on an axis, so its scale has no ratio to carry over.` | A scaled bone of `from` rests at a scale of zero. |
| `A track needs the property it animates, such as "position".` | A track has no `property`. |
| `The animator of "<path>" holds other layers than the state it restores. Restore a state into an animator with the same layers, added in the same order.` | `snapshots.restore` takes an animator to a step when it held other layers. |
| `The animator of "<path>" holds no clip named "<name>", which plays in the state it restores. Add the clip to the animator first.` | `snapshots.restore` takes an animator to a step that played a clip it no longer holds. |
| `The animator of "<path>" holds other skeleton modifiers than the state it restores. Restore a state into an animator with the same modifiers, added in the same order.` | `snapshots.restore` takes an animator to a step when it held other skeleton modifiers. |
| `The "<property>" track of "<target>" has no keys, while a track needs at least one key.` | A track has no times. |
| `The "<property>" track of "<target>" has key <key> at <time> seconds, before the key before it, while the times of a track never go back.` | The times of a track go back. |
| `The "<property>" track of "<target>" holds <count> values, while its <keys> keys of <components> components need <needed>.` | The values do not fill the keys. |
| `The "<property>" track of "<target>" holds <type> values, which change only by steps, so its interpolation is "step".` | A boolean or string track interpolates. |
| `The "<property>" track of "<target>" has a handle of key <key> that reaches past the key next to it, so the curve would go back in time.` | A Bezier handle lies past the next key. |
| `The <list> are a list of numbers or a float buffer.` | `times`, `values` or `handles` is another value. |
| `The item <place> of the option "tracks" is not a track.` | The `tracks` of a clip hold another value. |
| `The clip "<name>" holds the "<property>" track of "<target>" twice, while a clip animates each property of a target once.` | Two tracks of a clip move the same property. |
| `The clip "<name>" lasts <duration> seconds, while its keys and events run until <end> seconds.` | The `duration` of a clip is shorter than its keys or events. |
| `The clip "<name>" has an event without a name at <time> seconds. Give every event a name.` | An event has no name. |
| `The animation <index> of the glTF file "<path>" does not make a clip, since <problem>. Export the model again from the tool that made it, so it follows glTF 2.0.` | A document made in code holds an animation that breaks a rule of glTF. |
| `Every bone of a skeleton needs a name of its own, while the name "<name>" of bone <index> is empty or taken.` | Two bones share a name, or a bone has none. |
| `The bone "<name>" names the parent <index>, while the parent of a bone comes before it.` | A bone names a parent that comes after it. |
| `Joint <index> of a skin names bone <bone> of a skeleton of <count> bones.` | A joint of a skin names a bone the skeleton lacks. |
| `Vertex <index> of the skin weights names joint <joint> of a skin with <count> joints.` | A vertex names a joint the skin lacks. |
| `The weights of vertex <index> of the skin weights add up to <sum> and not to 1.` | The weights of a vertex do not add up to one. |
| `A vertex takes 4 or 8 influences, while <count> were asked for.` | `skinWeightsFromGltf` got other influences. |
| `Morph target <index> names vertex <vertex> at place <place>, while the vertices of a target grow and lie among the <count> vertices of the mesh.` | The vertices of a target are out of order or past the mesh. |
| `The morph target "<name>" holds <count> differences of an attribute for its <vertices> vertices.` | The differences of a target do not match its vertices. |
| `The morph target "<name>" has the name of another target, while each target needs a name of its own.` | Two targets of `animation3d.newMorphTargets` share a name. |
| `The options "normals" and "morphedNormals" come together, and so do "tangents" and "morphedTangents".` | `targets:apply` got one of a pair. |
| `The "<type>" component has no property "<name>".` | An animator or a bone attachment component gets a property it lacks. |
| `The property "<name>" of the "<type>" component takes <what>.` | An animator or a bone attachment component gets a value of another kind, such as a `loop` that names no way to play. |
| `The animator of "<path>" holds no clip named "<name>". Add the clip to the animator first.` | An animator is set to play a clip it lacks. |
| `The clip "<clip>" keys the property "<property>" of the "<component>" component of "<target>", which the component lacks.` | A clip that an animator starts keys a property that the component of its target lacks. |
| `The clip "<clip>" keys the property "<property>" of the "<component>" component of "<target>" with keys of the type "<type>", which that property does not take. A track keys a property that tweens animate with keys of its kind, or a property that holds a boolean or a text with a track of booleans or strings.` | A clip that an animator starts keys a property with keys that cannot write it. |
| `The animator of "<path>" holds a clip named "<name>" already.` | An animator gets a second clip of one name. |
| `A clip that joins an animator needs a name, which the animator plays it by.` | An animator gets a clip without a name. |
| `The track of "<target>" in the clip "<clip>" keys the animation track "<track>" with keys of the type "<type>", while a track of a plugin takes one to four numbers.` | Raised by `animator:addClip`, as its section explains. |
| `No blend node is named "<name>". Add the plugin that provides it to the app.` | Raised by the `blend` of an animator, as its section explains. |
| `The key "kind" of the table of "animator:addModifier" names no kind of skeleton modifier. The kinds are <kinds>.` | Raised by `animator:addModifier`, as its section explains. |
| `The animator of "<path>" holds no skeleton modifier named "<name>".` | Raised by `animator:modifierWeight` and `animator:fadeModifier` for a name of no modifier. |
| `The pose of a skeleton modifier moves only while its "apply" function runs. Use the pose that each call receives.` | A script uses a `ModifierPose3D` after its call ended. |
| `The blend of the animator of "<path>" needs at least one layer for the blend node "<name>".` | Raised by the `blend` of an animator, as its section explains. |
| `The blend of the animator of "<path>" names the layer "<layer>", which the animator lacks. Add the layer first.` | Raised by the `blend` of an animator, as its section explains. |
| `The blend of the animator of "<path>" names the layer "<layer>" twice.` | Raised by the `blend` of an animator, as its section explains. |
| `The blend parameter of the animator of "<path>" needs finite numbers.` | Raised by the `blendParameter` of an animator, as its section explains. |
| `The blend node "<name>" of the animator of "<path>" blends the layer "<layer>". Take the blend away before the layer.` | Raised by `animator:removeLayer`, as its section explains. |
| `The animator has no skeleton, so it has no pose. Give it one with "skeleton" first.` | `animator:modelMatrix` runs without a skeleton. |
| `The root node of the timeline player was destroyed, so the player has no nodes to show the sequence on.` | A player updates, or moves its time, after its root node went. |
| `The timeline names the node "<path>", which "<root>" lacks under it.` | A node of a sequence is no node under the root of its player. |
| `The node "<path>" holds no "<type>" component for the clips of the timeline. Add one to the node first.` | A node of a clip track has no `animator3d`, or a node of a sound or a track has no component of its type. |
| `The animator of "<path>" holds no clip named "<clip>" for the timeline. Add the clip to the animator first.` | A segment names a clip that the animator of its node lacks. |
| `The timeline moves the component type "<type>", which no plugin of the app adds.` | A track names a component type that the app lacks. |
| `The "<type>" component has no property "<property>" that the timeline can write.` | A track names a property that its component type lacks or only reads. |
| `The property "<property>" of the "<type>" component holds values that do not travel between keys. Give its keys the interpolation "step".` | A key of a property of text, an enum or a boolean travels to the next key, or a key travels from or to a value that holds a number without end. |
| `The "<property>" track of "<target>" holds quaternions, which a Bezier curve cannot shape, so its interpolation is "step", "linear" or "cubicSpline".` | A track of rotations takes the interpolation `'bezier'`. |
| `The "<property>" track of "<target>" has <keys> keys and <count> strings, while each key of a string track holds one string.` | The strings of a track do not match its times. |
| `The "<property>" track of "<target>" holds numbers, while a string track holds only its strings.` | A string track got `values` or `handles` of numbers. |
| `The "<property>" track of "<target>" holds strings, while only a string track takes them.` | A track of another type got strings. |
| `The "<property>" track of "<target>" has the time <time> at key <key>, while the times of a track are finite and zero or more seconds.` | A time of a track is negative or not finite. |
| `The "<property>" track of "<target>" holds <count> values, which do not give the same number of weights to each of its <keys> keys.` | The values of a track of morph weights do not divide by its keys. |
| `The "<property>" track of "<target>" holds the value <value> at place <place> of its values, while values are finite numbers.` | A value of a track is not finite. |
| `The "<property>" track of "<target>" holds the value <value> at key <key>, while a boolean track holds 0 or 1.` | A key of a boolean track holds another number. |
| `The "<property>" track of "<target>" holds Bezier handles, while only a Bezier track takes them.` | A track of another interpolation got `handles`. |
| `The "<property>" track of "<target>" holds <count> numbers of handles, while its <keys> keys of <components> components need <needed>.` | The handles do not fill the keys of a Bezier track. |
| `The "<property>" track of "<target>" has a handle of key <key> that is not a finite number.` | A Bezier handle is not finite. |
| `The "<property>" track of "<target>" has a handle of key <key> on the wrong side of it, while the in handle comes at or before its key and the out handle at or after it.` | The time of an in handle is above 0 or the time of an out handle is below 0. |
| `The "<property>" track of "<target>" cannot be quantized, since only numbers that interpolate by steps, lines or cubic splines can.` | A clip with a boolean, a string or a Bezier track is quantized. |
| `A trim runs from a start of zero or more seconds to an end at or after it, while it was given <start> and <end>.` | The ends of a trim are negative, not finite or the wrong way around. |
| `A resample runs from a start of zero or more seconds to an end at or after it, while it was given <start> and <end>.` | The ends of a resample are negative, not finite or the wrong way around. |
| `The time of a sample is not a number.` | A clip is sampled at a time that is no number. |
| `The clip "<name>" has the event "<event>" at <time> seconds, while events come at finite times of zero or more seconds.` | The time of an event is negative or not finite. |
| `The clip "<name>" has <count> tracks, so it has no track <index>.` | A track is asked for past the last one. |
| `The morph sequence "<name>" has no targets, while it plays at least one.` | A morph sequence got no targets. |
| `The morph sequence "<name>" plays at a positive number of frames per second, while it was given <rate>.` | The `framesPerSecond` of a morph sequence is not above 0. |
| `The morph sequence "<name>" has <count> targets, whose <keys> keys of weights pass the <limit> weights that a sequence holds at most.` | A morph sequence of too many targets. |
| `A clip player cannot follow another clip from a listener of its own events.` | A listener of a clip player gives that player another clip. Change the clip after the update. |
| `The buffer holds <count> values from its first one, while the player writes <needed>.` | The float buffer that a clip player writes into is too short. |
| `The glTF file "<path>" has <count> animations, so it has no animation <index>.` | A clip is asked for past the last animation of the document. |
| `The animation <index> of the glTF file "<path>" does not make a clip. <problem> Export the model again from the tool that made it, so it follows glTF 2.0.` | An animation of a file makes a track or a clip that breaks a rule of this table, which `<problem>` names. |
| `A skeleton holds from 1 to <limit> bones, while it was given <count>.` | A skeleton got no bones or too many. |
| `The rest pose of the bone "<bone>" holds a number that is not finite.` | The `position`, `rotation` or `scale` of a bone is not finite. |
| `The parent of the bone "<bone>" is the place of a bone counted from 1, while it was given <place>.` | The `parent` of a bone is below 1. Leave it out for a root. |
| `The glTF file "<path>" has <count> skins, so it has no skin <index>.` | A skeleton or a skin is asked for past the last skin of the document. |
| `The glTF file "<path>" has no skins, so it makes no skeleton.` | A skeleton is made from a document without skins. |
| `The joints of <skin> of the glTF file "<path>" make a skeleton of <count> bones with the nodes above their joints, while a skeleton holds <limit> at most. Export the model again from the tool that made it with fewer bones.` | A file has a skeleton of too many bones. |
| `The joints of <skin> of the glTF file "<path>" do not make a skeleton. <problem> Export the model again from the tool that made it, so it follows glTF 2.0.` | The joints of a file break a rule of skeletons, which `<problem>` names. |
| `The skin <skin> of the glTF file "<path>" names node <node>, which the file lacks. Export the model again from the tool that made it, so it follows glTF 2.0.` | A document made in code holds a skin whose joint is no node. |
| `The nodes above node <node> of the glTF file "<path>" do not form a tree. Export the model again from the tool that made it, so it follows glTF 2.0.` | A document made in code holds nodes that are their own ancestors. |
| `Joint <index> of a skin names its bone by its place counted from 1, while it was given <place>.` | The `bone` of a joint of a skin is missing or below 1. |
| `A skin holds from 1 to <limit> joints, while it was given <count>.` | A skin got no joints or too many. |
| `The inverse bind matrix of joint <index> of a skin is not a finite affine matrix, whose last row is 0, 0, 0 and 1.` | The `inverseBindMatrix` of a joint holds a projection or a number that is not finite. |
| `The skin <index> of the glTF file "<path>" has <count> joints, while a skin holds from 1 to <limit>. Export the model again from the tool that made it with fewer bones.` | A skin of a file has too many joints. |
| `The inverse bind matrices of the skin <index> of the glTF file "<path>" are not an accessor of matrices. Export the model again from the tool that made it, so it follows glTF 2.0.` | The accessor of the inverse bind matrices of a file holds another type. |
| `The skin <index> of the glTF file "<path>" holds fewer inverse bind matrices than its <count> joints. Export the model again from the tool that made it, so it follows glTF 2.0.` | A file lacks the matrices of some joints. |
| `Joint <joint> of skin <skin> of the glTF file "<path>" is node <node>, which the skeleton has no bone of. Make the skeleton of the same skin.` | A skin takes a skeleton that was made from another skin. |
| `The skin <index> of the glTF file "<path>" does not make a skin. <problem> Export the model again from the tool that made it, so it follows glTF 2.0.` | A skin of a file breaks a rule of this table, which `<problem>` names. |
| `The palette of <joints> joints takes <needed> values, while the buffer holds <count> from its first one.` | The float buffer of `skin:palette` is too short. |
| `The dual quaternion palette of <joints> joints takes <needed> values, while the buffer holds <count> from its first one.` | The float buffer of `skin:dualQuatPalette` is too short. |
| `The mesh has <count> primitives, counted from 1, so it has no primitive <index>.` | The `primitive` of the skin weights or the morph targets of a document is past the last one. |
| `Vertex <vertex> of the skin weights has the weight <weight>, while weights are finite and zero or more.` | A weight of a vertex is negative or not finite. |
| `Vertex <vertex> of the skin weights names joint <joint> twice.` | Two influences of a vertex name one joint. |
| `The joints and weights of <primitive> hold different numbers of vertices. Export the model again from the tool that made it, so it follows glTF 2.0.` | A primitive of a file has more joints than weights, or fewer. |
| `The <primitive> has no joints and weights, so a skin cannot bend it.` | `skinWeightsFromGltf` reads a primitive without the attributes `JOINTS_0` and `WEIGHTS_0`. |
| `Vertex <vertex> of <primitive> names joint <joint> with the weight <weight> of a skin with <count> joints. Export the model again from the tool that made it, so it follows glTF 2.0.` | A vertex of a file names a joint that its skin lacks. |
| `Vertex <vertex> of <primitive> has no weight, while the weights of a vertex add up to one. Export the model again from the tool that made it, so it follows glTF 2.0.` | Every weight of a vertex of a file is zero. |
| `The joints and weights of <primitive> do not make skin weights. <problem> Export the model again from the tool that made it, so it follows glTF 2.0.` | The influences of a file break a rule of this table, which `<problem>` names. |
| `The joints of the skin weights take <needed> values, while the buffer holds <count> from its first one.` | The float buffer of `weights:readJoints` is too short. |
| `The weights of the skin weights take <needed> values, while the buffer holds <count> from its first one.` | The float buffer of `weights:readWeights` is too short. |
| `The <list> of <count> vertices take <needed> values, while the buffer holds <size>.` | A float buffer of positions, normals or tangents that `weights:skin` or `targets:apply` reads or writes is too short. |
| `The <list> hold <count> numbers, while they take three for each vertex.` | The `positions`, `normals` or `tangents` of a morph target do not come in threes. |
| `The vertices of morph target <index> are whole numbers counted from 1, while one of them is <value>.` | A vertex of a morph target is below 1. |
| `The morph target "<name>" holds a difference that is not finite.` | A difference of a target is not finite. A target without a name reads `Morph target <index>` in the sentences of the targets. |
| `The primitive <index> of mesh <mesh> of the glTF file "<path>" has no attributes for its morph targets to move. Export the model again from the tool that made it, so it follows glTF 2.0.` | `morphTargetsFromGltf` reads a primitive without vertices. |
| `The attribute "<name>" of the <primitive> names accessor <index>, which the file lacks. Export the model again from the tool that made it, so it follows glTF 2.0.` | A document made in code holds a primitive with an accessor it lacks. |
| `Morph target <index> of <primitive> moves "<attribute>" by an accessor that is not of 3D vectors. Export the model again from the tool that made it, so it follows glTF 2.0.` | A target of a file holds differences of another type. |
| `Morph target <index> of <primitive> moves "<attribute>" of a number of vertices other than the primitive's. Export the model again from the tool that made it, so it follows glTF 2.0.` | A target of a file has more differences than its primitive has vertices, or fewer. |
| `The morph targets of <primitive> do not make morph targets. <problem> Export the model again from the tool that made it, so it follows glTF 2.0.` | The targets of a file break a rule of this table, which `<problem>` names. |
| `The accessor <index> of <primitive> holds numbers other than whole unsigned numbers. Export the model again from the tool that made it, so it follows glTF 2.0.` | The joints of a file are fractions or signed numbers. |
| `The <value> of a character of a pose batch is a finite number, while it was given <number>.` | `batch:setTime` or `batch:setSpeed` got a number that is not finite. |
| `A pose batch updates by a finite time step of zero or more seconds, while it was given <seconds>.` | `batch:update` got a negative step or one that is not finite. |
| `The times of <count> characters take <count> values, while the buffer holds <size> from its first one.` | The float buffer of `batch:setTimes` is too short. |
| `The palettes of the batch take <needed> values, while the buffer holds <size> from its first one.` | The float buffer of `batch:readPalettes` is too short. |
| `The mask of the layer of the clip "<clip>" holds one weight for each of the <count> bones, while it holds <size>.` | The mask of a layer that a clip samples into a pose has another number of weights than the skeleton has bones. |
| `The speed of an animator is a finite number.` | The `speed` of an animator is not finite. |
| `A layer of an animator plays a clip, so its option "clip" names a clip of the animator.` | `animator:addLayer` got no `clip`. |
| `The skeleton modifier "<name>" of the animator of "<path>" is in an animator already, whose skeleton it is bound to. Make a modifier of its own for each animator, or remove it from the other one first.` | One modifier joins two animators. |
| `The kind of skeleton modifier "<name>" made no modifier.` | The function of a kind that a script or a plugin added returned nothing. |
| `The kind of skeleton modifier "<name>" ended with its owner.` | A kind that a script added is used after its owner ended. |
| `The skeleton has <count> bones, so it has no bone <index>.` | A script modifier reads or writes a bone past the last one. |
| `The animator of "<path>" holds no clip named "<clip>", which its blend tree plays. Add the clip to the animator first.` | A blend tree names a clip that its animator lacks. |
| `The skeleton of the animator of "<path>" has no bone "<bone>", which a mask of its blend tree names.` | A mask of a blend tree names a bone that the skeleton lacks. |
| `The blend node "<name>" left its registry while the animator of "<path>" still blended with it. Remove a blend node once the animators that blend with it ended.` | A plugin or a script took its blend node away too early. |
| `The blend node "<name>" gave the layer "<layer>" the weight <weight>, while a weight is from 0 to 1.` | A blend node that a script or a plugin added answers a weight out of range. |
| `The script node "<name>" weighs a layer that its animator no longer holds. Remove the node with its connection before its layers.` | A layer leaves while a blend node written in Lua still weighs it. |
| `The animation track "<name>" left its registry while the animator of "<path>" still played it. Remove a track once the animators that play it ended.` | A plugin took a kind of track away too early. |
| `The bone attachment property "offsetPosition" takes finite numbers.` | The `offsetPosition` of a `boneAttachment3d` component is not finite. |
| `The chain from "<root>" to "<tip>" names the bone "<bone>", which the skeleton lacks.` | The `root` or the `tip` of a chain of bones, such as that of `ccd` or `fabrik`, is no bone of the skeleton. |
| `The bone "<tip>" does not hang under the bone "<root>", so the two make no chain.` | The `tip` of a chain is not below its `root`. |
| `The chain from "<root>" to "<tip>" limits the bone "<bone>", which is no joint above its tip.` | A key of the `limits` of a chain names a bone outside it, or its tip. |
| `The bone map names "<bone>" twice. Give each bone of the profile one bone.` | A bone map made in code names one bone of the profile twice. |
| `The conversion of a transform names the bone "<bone>", which the skeleton lacks.` | A bone of a `convertTransform` modifier is no bone of the skeleton. |
| `The copy of a transform names the bone "<bone>", which the skeleton lacks.` | The `bone` of a `copyTransform` modifier is no bone of the skeleton. |
| `The copy of a transform names the source "<bone>", which the skeleton lacks.` | The `source` of a `copyTransform` modifier is no bone of the skeleton. |
| `The distribution of twist names the bone "<bone>", which the skeleton lacks.` | A bone of a `twistDistribution` modifier is no bone of the skeleton. |
| `The distribution of twist names the source "<bone>", which the skeleton lacks.` | The `source` of a `twistDistribution` modifier is no bone of the skeleton. |
| `The limb of two bones names the bone "<bone>", which the skeleton lacks.` | A bone of a `twoBone` modifier is no bone of the skeleton. |
| `The limit of angular velocity names the bone "<bone>", which the skeleton lacks.` | A bone of a `limitAngularVelocity` modifier is no bone of the skeleton. |
| `The limit of rotations names the bone "<bone>", which the skeleton lacks.` | A bone of a `limitRotation` modifier is no bone of the skeleton. |
| `The look at a target names the bone "<bone>", which the skeleton lacks.` | The bone of a `lookAt` modifier is no bone of the skeleton. |
| `The placement of feet names the hips "<bone>", which the skeleton lacks.` | The `hips` of a `footPlacement` modifier is no bone of the skeleton. |
| `The collider of spring bones names the bone "<bone>", which the skeleton lacks.` | A collider of a `springBones` modifier hangs from no bone of the skeleton. |
| `Spring bones need at least one chain.` | The `chains` of a `springBones` modifier are empty. |
| `Spring bones need a stiffness, a damping and a radius of at least zero.` | A setting of a `springBones` modifier is negative. |
| `Spring bones need a gravity of finite numbers.` | The gravity of a `springBones` modifier is not finite. |
| `The scale of a tracked body is a finite number above zero, while it was given <scale>.` | The `scale` of a `trackedBody` modifier is zero, negative or not finite. |
| `The lowest confidence of a tracked body is from 0 to 1, while it was given <confidence>.` | The lowest confidence of a `trackedBody` modifier is out of range. |
| `The tracked body names the bone "<bone>", which the skeleton lacks.` | A `trackedBody` modifier maps a joint to no bone of the skeleton. |
| `The tracked body names the joint "<joint>", which the body of XR lacks.` | A `trackedBody` modifier maps a joint that the body of XR does not have. |
| `The tracked body moves the bone "<bone>" by two joints. Give each joint a bone of its own.` | A `trackedBody` modifier maps two joints to one bone. |
| `The lowest confidence of a tracked face is from 0 to 1, while it was given <confidence>.` | The lowest confidence of a `trackedFace` modifier is out of range. |
| `The tracked face names the bone "<bone>", which the skeleton lacks.` | A `trackedFace` modifier names no bone of the skeleton. |
| `The tracked hand names the bone "<bone>", which the skeleton lacks.` | A `trackedHand` modifier maps a joint to no bone of the skeleton. |
| `The tracked hand names the joint "<joint>", which the hand skeleton of XR lacks.` | A `trackedHand` modifier maps a joint that the hand of XR does not have. |
| `The tracked hand moves the bone "<bone>" by two joints. Give each joint a bone of its own.` | A `trackedHand` modifier maps two joints to one bone. |
| `The tracked hand maps the joint "<joint>" to the bone "<bone>", while that joint has no joint after it on its finger. Map the joints before the tips.` | A `trackedHand` modifier maps the tip of a finger, which turns nothing. |
| `<place> lies above "maxTwist", while the twist of a joint turns from its minimum to its maximum.` | The `minTwist` of a joint limit is above its `maxTwist`. The place names the key, as in every sentence of a table that this page describes. |
| `<place> needs a number above 0 and up to <limit>, not <value>.` | The `duration` of a timeline, or of a segment of it, is 0 or longer than what is left of the timeline. |
| `<place> holds <count> entries, while a list of a timeline holds at most <limit>.` | A list of a timeline is too long. |
| `<place> names a node that another clip track of the timeline names. Put the segments of one node in one track.` | Two clip tracks of a timeline move one node. |
| `<place> starts at <time> seconds, before the segment two before it ends at <end> seconds. At most two segments of a node overlap at a time.` | Three segments of one clip track overlap. |
| `<place> ends at <time> seconds, while the segment before it ends at <end> seconds. End a segment after the segment that it takes over from.` | A segment of a clip track lies inside the one before it. |
| `<place> cuts at <time> seconds, while the cut before it is at <other> seconds. Put the cuts in order of their times.` | The camera cuts of a timeline are out of order. |
| `<place> starts at <time> seconds, before the sound before it at <other> seconds. Put the sounds in order of their starts.` | The sounds of a timeline are out of order. |
| `<place> starts at <time> seconds, before the sound of the same node ends at <end> seconds. A node plays one sound at a time.` | Two sounds of one node overlap. |
| `<place> moves a property of a node that another track of the timeline moves. Put the keys of one property in one track.` | Two property tracks of a timeline move one property. |
| `<place> comes at <time> seconds, while the key before it comes at <other> seconds. Put the keys in order of their times.` | The keys of a property track are out of order. |
| `<place> needs "position", "rotation", "scale", "visible" or a component type and one of its properties joined by a dot, such as "sound3d.volume", not <value>.` | The `property` of a property track names none of them. |
| `<place> needs a component type and one of its properties joined by a dot, such as "sound3d.volume", not <value>.` | The `property` of a property track lacks the name before or after its dot. |
| `<place> needs a list of one key or more, not <value>.` | The `keys` of a property track are empty. |
| `<place> needs "step", since the visibility of a node holds until the next key, not <value>.` | A key of `visible` takes another interpolation. |
| `<place> needs a list of four numbers, the x, y, z and w of a rotation, not <value>.` | A key of `rotation` holds another value. |
| `<place> needs a rotation with a length above 0, not <value>.` | A key of `rotation` holds four zeros. |
