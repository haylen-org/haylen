# 🏃 3D animation

This guide explains how Haylen animates 3D models and scenes with the module `haylen.animation3d`. It covers tracks, the keys of one property over time, the four ways values run between keys, clips that hold the tracks of one animation, the clips of glTF files, players that run a clip over time and report its events, and the edits that make new clips, timelines that play a whole cinema scene, skeletons with their poses and the additive layers that add one clip over another, skins with their palettes and the weights of their vertices, skinning on the CPU, crowds of characters posed on the job system, animators that play clips on the nodes of trees with the script nodes that blend their layers and the nodes that follow their bones, and morph targets with the face expressions of face tracking. The [`haylen.animation3d` reference](../lua-api/animation3d.md) lists every function, option and error.

## Tracks

A track holds the keys of one property of one target. A key is a time in seconds and a value. The target names a node or a bone, such as `Hips`, and the property names what moves:

- `position`, `rotation` and `scale` move the transform of a node or a bone.
- `weights` moves the weights of the [morph targets](#morph-targets) of a mesh, the shapes that bend it, such as a smile.
- `visible`, with boolean keys, shows and hides a node with its descendants.
- A path `<component>.<property>` names a property of a component of the target node, such as `mesh3d.tint`, `light3d.intensity` or `camera3d.fieldOfView`, which an [animator](#animators-on-nodes) writes. Tracks of booleans and strings write any such property that holds one, and the other types write the ones that tweens animate.
- Any other path names a value that no component holds, such as `mood`, which the app reads, or a track that a plugin adds by name.

Each track holds values of one type: a number, a `vec2`, a `vec3` or a `vec4`, a `quat` for rotations, a `color` in linear light, the `weights` of the morph targets of a mesh with one number per target, a `boolean` or a `string`. Booleans and strings change only by steps, so they suit things that switch, such as whether a node shows or which face a sprite of a character wears.

```lua
local animation3d = require('haylen.animation3d')
local m = require('haylen.math')

local turn = m.fromAxisAngle(m.up(), math.pi / 2)
local spin = animation3d.newTrack({target = 'Turret', property = 'rotation', type = 'quat', times = {0, 1}, values = {0, 0, 0, 1, turn.x, turn.y, turn.z, turn.w}})
local glow = animation3d.newTrack({target = 'Lamp', property = 'light3d.intensity', times = {0, 0.5, 1}, values = {1, 4, 1}})
local face = animation3d.newTrack({target = 'Hero', property = 'face', type = 'string', interpolation = 'step', times = {0, 0.8}, strings = {'calm', 'angry'}})
print(spin:sample(0.5), glow:sample(0.25), face:sample(1))
```

A track never changes once made, and every edit returns a new track. A time before the first key gives the first value and a time after the last key gives the last value. Two keys at one time make an instant jump: the later key shows from that time on.

## Interpolation

The interpolation of a track says how values run between keys, with the names of the shared [interpolations](../lua-api/animation.md#interpolations) of `haylen.animation`:

- `step` holds the value of a key until the next key.
- `linear` runs in a straight line. A rotation runs along the shorter arc between its keys at a constant speed, so a turn never takes the long way around.
- `cubicSpline` is the cubic Hermite spline of glTF. Each key holds an in tangent, its value and an out tangent, in units per second, so a curve leaves and reaches each key at the speed its tangents give. A rotation becomes a unit quaternion again after each sample.
- `bezier` runs along a cubic Bezier curve through the handles of each key, as the curve editors of animation tools draw them. A handle is a time and a value as offsets from its key: the in handle comes at or before its key, and the out handle at or after it, each within the time to the key next to it, so the curve never goes back in time.

```lua
local animation3d = require('haylen.animation3d')

-- Each key gives four numbers per component: the time and value of its in handle, then of its out handle.
local ease = animation3d.newTrack({target = 'Door', property = 'angle', interpolation = 'bezier', times = {0, 2}, values = {0, 1.5}, handles = {0, 0, 0.6, 0, -0.6, 0, 0, 0}})
print(ease:sample(0.2), ease:sample(1), ease:sample(1.8))
```

Sampling is deterministic: one time always gives the same value, whatever was sampled before, and a time on a key gives the value of that key exactly. A sample finds its key from the key of the last sample in a step or two, so a clip that plays forward or backward costs no search.

The curve between two keys may pass the values of both, such as a spline that swings below the 0 of a light that fades out. A track with a `min` or a `max` gives the nearest value inside them there:

```lua
local animation3d = require('haylen.animation3d')

local fade = animation3d.newTrack({target = 'Lamp', property = 'light3d.intensity', interpolation = 'cubicSpline', min = 0, times = {0, 1}, values = {0, 1, -6, 0, 0, 0}})
print(fade:sample(0.5)) -- 0.0, where the curve alone gives -0.25
```

## Clips

A clip holds the tracks of one animation, such as a walk or the opening of a door, and named events at moments of it, such as each footstep. Each property of a target has one track in a clip. A clip lasts until its last key or event, or for the duration it names.

A clip samples every track at once into one float buffer, the components of each track one after another in the order of the tracks. The method `clip:offset` gives the place of the first number of a track. So a clip of a hundred bones samples in one call, and the code that applies the values reads the buffer.

```lua
local animation3d = require('haylen.animation3d')
local collections = require('haylen.collections')

local open = animation3d.newClip({
    name = 'open',
    tracks = {
        animation3d.newTrack({target = 'Door', property = 'angle', times = {0, 1}, values = {0, 1.5}}),
        animation3d.newTrack({target = 'Door', property = 'position', type = 'vec3', times = {0, 1}, values = {0, 0, 0, 0, 0.1, 0}}),
    },
    events = {{time = 0.9, name = 'creak', data = {volume = 0.5}}},
})
local values = collections.newFloatBuffer(open.valueCount)
open:sample(0.5, values)
print(values[open:offset('Door', 'angle')])
```

## Clips of glTF files

The animations of a [glTF file](gltf.md) become clips with `animation3d.clipFromGltf` and `animation3d.clipsFromGltf`. Each channel of an animation becomes a track, with the times, values and interpolation of its sampler: translation becomes `position`, rotation `rotation`, scale `scale` and the morph weights `weights`.

The extension `KHR_animation_pointer` lets a channel animate any property of a file by its JSON pointer, such as `/materials/0/pbrMetallicRoughness/baseColorFactor` or `/extensions/KHR_lights_punctual/lights/1/intensity`, and the clip keys what each pointer names:

- The translation, rotation, scale and morph weights of a node become the tracks of its core paths, and its `KHR_node_visibility` the `visible` track of the node. Its `KHR_node_selectability` and `KHR_node_hoverability` become the boolean tracks `selectable` and `hoverable`, which the [behavior graph](behaviors.md) of the file reads.
- The morph weights of a mesh become the `weights` track of every node of the mesh that the animation does not give weights of its own.
- The field of view, the height of an orthographic view and the near and far planes of a camera become the tracks `camera3d.fieldOfView`, `camera3d.orthographicSize`, `camera3d.nearPlane` and `camera3d.farPlane` of every node of the camera, with the orthographic size twice the `ymag` of the file.
- The color, intensity, range and cone of a light of `KHR_lights_punctual` become the tracks `light3d.color`, `light3d.intensity`, `light3d.range`, `light3d.innerConeAngle` and `light3d.outerConeAngle` of every node of the light.
- A property of a material, of a layer of a material or of a texture transform becomes a track of the graphics of 3D, `haylen.graphics3d.material`, whose target is the pointer. The animator of a copy of a [model](models.md#animated-materials-of-gltf) hands it the values, and it writes them into a material of that copy alone.
- The playhead and the loop of the video of a texture of `KHR_texture_video` become a track of the graphics of 3D, `haylen.graphics3d.video`, whose target is the pointer. The [video](models.md#videos-of-gltf) follows the playhead of the animation.
- The properties of the nodes and the sources of `KHR_audio_graph` become a track of the graphics of 3D, `haylen.graphics3d.sound`, whose target is the pointer. The [sounds](models.md#sounds-of-gltf) of the copy that plays the clip take the values, and the other copies keep theirs.

A property of a material, a light or a camera that takes only some values, such as an intensity of 0 or more, gives its track the `min` and `max` of those values, so where a curve passes them the property takes the nearest one. A key of the file outside them plays the same way, and the log names the file, the property and its values once as the clip is made. The angles of a cone and the planes of a camera also bound each other. Where a clip carries the inner angle past the outer one, or the near plane past the far one, the inner angle or the near plane stops right before the other, or the outer angle or the far plane right after it where the clip moves that one alone. The outer angle of a spot light that casts shadows stays below a right angle.

The width of an orthographic camera and the aspect ratio of a perspective one, which follow the view that draws the camera, and the pointers to properties that Haylen does not read, such as those of an extension of another vendor, make no track, and the property `skippedChannels` of a model counts them.

A track names its node by the name of the node in the file, so a clip of one file moves the nodes of the same names in another file, such as a walk exported alone that plays on every character of the same rig. A node without a name, or whose name another node of the file shares, takes its glTF pointer instead, such as `/nodes/3`, which names it by its place in the file. The reader checks the data of every animation, and the clip checks again what it reads, so a document made in code cannot make a clip of hostile data either.

```lua
local animation3d = require('haylen.animation3d')
local gltf = require('haylen.gltf')

local document = gltf.read('models/robot.glb')
for _, clip in ipairs(animation3d.clipsFromGltf(document)) do
    print(clip.name, clip.duration, #clip.tracks)
end
local wave = animation3d.clipFromGltf(document, document.animations[1])
```

## Players

A `ClipPlayer3D` runs one clip over time. Each `player:update(dt)` moves its time by `dt` times its speed, samples the clip into its values and reports the events it passed. Its [loop mode](../lua-api/animation.md#loop-modes), which every animation object of both dimensions shares, says what happens at the ends:

- `'loop'` starts again from the other end, so a walk repeats without end.
- `'once'` stops at the end and reports `'complete'`, such as an attack.
- `'pingPong'` turns and plays the other way, such as a pendulum.

A negative speed plays backward, and the player wraps or turns at the start the same way. A paused player keeps its time and reports nothing. Setting `player.time` moves the player without passing the events between, and the next update reports the events at that time. Setting the clip that a player plays already changes nothing, so `player.time = 0` is what plays an attack of `'once'` again after its end.

Events reach the listeners of `player:on('event', listener, {owner = owner})` as `{name, time, data}`, in the order the player passes them, on the frame thread inside the update. A listener ends with its owner, so nothing runs for a scene that is gone. An update far longer than the clip, such as after the app was in the background, reports the events of the last three passes it makes, as the 2D skeletons do. A glTF file holds no events, so the app gives a clip its own, as this example does for the steps of a walk:

```lua
local animation3d = require('haylen.animation3d')
local gltf = require('haylen.gltf')
local scene = require('haylen.scene')

local document = gltf.read('models/robot.glb')
local source = animation3d.clipFromGltf(document, document.animations[1])
local walk = animation3d.newClip({
    name = source.name,
    tracks = source.tracks,
    events = {
        {time = 0.1, name = 'step', data = {foot = 'left'}},
        {time = 0.6, name = 'step', data = {foot = 'right'}},
    },
})
local player = animation3d.newClipPlayer(walk, {loop = 'loop', speed = 1.2})

scene.push({
    enter = function(self)
        player:on('event', function(event)
            print('Footstep of the foot ' .. event.data.foot .. '.')
        end, {owner = self})
    end,
    update = function(self, dt)
        player:update(dt)
        local hips = player:value('Hips', 'position')
    end,
})
```

## Editing clips

Clips are made and edited in Lua and in C++, and every edit returns a new clip:

- `clip:trimmed(start, end)` keeps the part between two times, moved to start at zero, with its events. The curves stay exact, since the trim adds keys at both ends that keep the shape of each curve.
- `clip:joined(other)` plays another clip after this one, joining the tracks of the same property of the same target.
- `clip:resampled(framesPerSecond)` gives every track that interpolates keys at a fixed rate, while tracks of steps keep their keys.
- `clip:optimized(tolerance)` drops the keys that a line between the kept keys brings back within the tolerance, in the units of each track and in radians for rotations.
- `clip:compressed(tolerance)` drops keys the same way and keeps values in 16-bit steps of the range of each track where that stays within the tolerance, which takes about half the memory. A build does the same to the clips of a model with [`animation.quantize`](models.md#clips), and a clip of a glTF file whose keys are 8-bit or 16-bit numbers keeps them in 16-bit steps by itself.
- `clip:toAdditive(reference)` makes the clip relative to the pose of another clip, which an [additive layer](#additive-layers) adds over another animation, such as a wave over a walk. Positions and other values become differences, scales ratios and rotations turns from the reference.
- `animation3d.clipFromMorphSequence(target, targetCount)` plays the morph targets of a mesh one after another, each one fully at its frame, such as the frames of a mouth that a tool baked as targets.

```lua
local animation3d = require('haylen.animation3d')
local gltf = require('haylen.gltf')

local document = gltf.read('models/robot.glb')
local all = animation3d.clipFromGltf(document, document.animations[1])
local intro = all:trimmed(0, 1.5):renamed('intro')
local light = all:resampled(30):compressed(0.001)
local wave = animation3d.clipFromGltf(document, document.animations[2]):toAdditive(all, {time = 0})
print(intro.duration, light.memorySize, all.memorySize, wave.name)
```

## Skeletons and poses

A skeleton is the hierarchy of the bones of a character. Each bone has a name, a parent and a rest pose, its position, rotation and scale relative to its parent when nothing moves it. A skeleton is shared data, so a hundred characters of one model share one skeleton, and each character keeps its own `Pose3D`, the local transform of each bone.

`animation3d.skeletonFromGltf` makes the skeleton of a skin of a glTF file. Its bones are the joints of the skin and every node above them, so a node between two joints, or the node of the armature above the hips, places the joints as the file does. Each bone takes the name of its node by the same rule as the tracks of clips, so a clip of the file, or of another file of the same rig, moves the bones of the names it targets.

A pose samples a clip with `pose:sample(clip, time)`, which writes the tracks of `position`, `rotation` and `scale` of each bone that the clip moves and leaves the other bones as they are. The other tracks of the clip, such as the morph weights of a face, belong to other parts of the engine. Then `pose:computeModelMatrices()` gives each bone its matrix in the space of the skeleton, its parent's matrix times its own transform, which attaches things to a bone, such as a sword to a hand.

```lua
local animation3d = require('haylen.animation3d')
local gltf = require('haylen.gltf')

local document = gltf.read('models/knight.glb')
local skeleton = animation3d.skeletonFromGltf(document, document.skins[1])
local walk = animation3d.clipFromGltf(document, document.animations[1])
local pose = animation3d.newPose(skeleton)
pose:sample(walk, 0.4)
pose:computeModelMatrices()
local hand = pose:modelMatrix('RightHand'):apply({0, 0, 0})
print(skeleton.boneCount, hand)
```

A pose that code of the app computes for every bone at once, such as the answer of a solver or a pose that arrives from the network, moves through a `FloatBuffer` of ten floats for each bone, the position, the rotation and the scale, with `pose:writeTransforms(buffer)` and `pose:readTransforms(buffer)`, so it crosses into the engine in one call instead of one `setTransform` for each bone.

## Additive layers

An additive layer adds the motion of one clip over the pose that another clip gave, such as a wave of the arm over a walk, a breath over any idle or a flinch over a run. The clip of the layer is an additive clip, which `clip:toAdditive(reference)` makes from a clip and the pose of a reference, so it holds only what changes from that pose.

`pose:sampleAdditive(clip, time, {weight, mask})` adds an additive clip at a time over the bones that the pose holds, after `pose:sample` wrote the base. The `weight`, from 0 to 1, says how much of the layer shows: each position adds the weight times the difference, each rotation turns by that share of the turn of the clip, and each scale multiplies by the ratio of the clip raised to the weight. A `mask` names the bones that the layer moves, each with a weight of its own from 0 to 1, so a wave moves the arm and the shoulder and leaves the legs to the walk, and a bone that the mask leaves out keeps the base. A layer of a weight that rises from 0 to 1 over a few frames blends in without a jump.

The difference of a clip made additive against its own pose at a time, added over that pose at full weight, brings the clip back, and at half the weight it plays half its motion around that pose. An override layer is the other kind: `pose:sampleBlend(clip, time, {weight, mask})` moves each bone of its mask the share of its weight toward a plain clip, such as an aim that takes over the spine of a run.

```lua
local animation3d = require('haylen.animation3d')
local gltf = require('haylen.gltf')

local document = gltf.read('models/knight.glb')
local skeleton = animation3d.skeletonFromGltf(document, document.skins[1])
local walk = animation3d.clipFromGltf(document, document.animations[1])
local wave = animation3d.clipFromGltf(document, document.animations[2]):toAdditive(walk, {time = 0})
local pose = animation3d.newPose(skeleton)
pose:sample(walk, 0.4)
pose:sampleAdditive(wave, 0.4, {weight = 0.8, mask = {RightShoulder = 1, RightArm = 1, RightHand = 1}})
pose:computeModelMatrices()
```

## Retargeting

Retargeting plays the clip of one character on another, such as a run made for a hero on a robot with other bone names, other proportions and arms that rest lower. The bridge between the two is the humanoid profile, 55 standard bones of a human body, from the `hips` and the `spine` to the three bones of each finger, of which the fifteen bones of the hips, the spine, the head, the arms, the hands, the legs and the feet are required. A bone map, `animation3d.newBoneMap(skeleton, bones)`, says which bone of a skeleton plays each bone of the profile, and a skeleton whose bones carry the names of the profile maps itself without the table. The [reference](../lua-api/animation3d.md#bonemap3d) lists every bone of the profile.

`clip:retargeted(from, to)` returns a new clip for the skeleton of the map `to`. Both skeletons first measure their body from the rest pose: up from the hips to the head, to the left from the right leg to the left leg, and the height of the hips over the feet. Each mapped bone then measures its rest pose against the pose of the profile, where the spine points up, the arms and the fingers point straight out to the sides, the legs point down and the feet point ahead. At each key, every bone of `to` turns in the space of its body as its bone of `from` turns in the space of the other body, both counted from the pose of the profile, so a skeleton that rests in a T-pose drives one that rests with its arms down, and bones whose axes point other ways, or a character that faces another way, still move alike. The hips also move: their change of place carries over in the space of the body, scaled by the ratio of the heights of the hips, so a character half as tall steps half as far. The other bones keep the lengths of `to`.

A bone that only one skeleton has needs care. A bone of the profile that `to` lacks, such as an upper chest, passes its turn to the mapped bones below it, so the neck of `to` takes the turn of both. A bone that `from` lacks stays at its rest pose on `to`. A bone that the clip moves without a way to reach `to`, such as a bone of a tail that the map leaves out or a finger of a skeleton without fingers, makes the retarget fail with a sentence that names the bone, and the option `ignoredBones` leaves such bones behind on purpose.

```lua
local animation3d = require('haylen.animation3d')
local gltf = require('haylen.gltf')

local hero = gltf.read('models/hero.glb')
local robot = gltf.read('models/robot.glb')
local heroMap = animation3d.newBoneMap(animation3d.skeletonFromGltf(hero, hero.skins[1]))
local robotMap = animation3d.newBoneMap(animation3d.skeletonFromGltf(robot, robot.skins[1]), {hips = 'Pelvis', spine = 'Torso', head = 'Head', leftUpperArm = 'Arm.L', leftLowerArm = 'Forearm.L', leftHand = 'Hand.L', rightUpperArm = 'Arm.R', rightLowerArm = 'Forearm.R', rightHand = 'Hand.R', leftUpperLeg = 'Thigh.L', leftLowerLeg = 'Shin.L', leftFoot = 'Foot.L', rightUpperLeg = 'Thigh.R', rightLowerLeg = 'Shin.R', rightFoot = 'Foot.R'})
local run = animation3d.clipFromGltf(hero, hero.animations[1]):retargeted(heroMap, robotMap, {framesPerSecond = 30})
local animator = animation3d.animator(robotNode:component('animator3d'))
animator:addClip(run)
```

A retarget runs once, when a clip loads, and the clip it returns plays like any other, so a game retargets its clips at the start of a level or keeps the results, and nothing of it runs in a frame.

## Skins and palettes

A skin names the joints that bend a mesh: bones of a skeleton, each with its inverse bind matrix, which brings a vertex of the mesh into the space of its bone at rest. The palette of a pose holds one matrix for each joint, the model matrix of its bone times its inverse bind matrix, so a joint at rest moves nothing and a joint that turns turns the vertices that follow it. A skin has no limit on its joints other than the bones of a skeleton.

`skin:palette(pose, buffer)` writes twelve floats for each joint, the first three rows of its matrix, which is the layout that a texture or a buffer of joints holds on the GPU. `skin:dualQuatPalette(pose, buffer)` writes the rotation and the translation of each joint as a dual quaternion, which blends without the loss of volume that blended matrices show at twisted joints, such as a forearm that turns at the wrist. Dual quaternions hold no scale, so their rotations come from the rotations of the pose, and a skin whose joints scale, such as a character that grows, blends matrices. They hold no mirror either: a bone that is mirrored at rest, such as the left arm of a rig that a tool mirrored from the right one, bends well, while a bone that only the pose mirrors bends without its mirror.

## Skin weights

Each vertex of a skinned mesh follows a few joints by weights that add up to one. A glTF file gives them in sets of four, `JOINTS_0` and `WEIGHTS_0`, then `JOINTS_1` and `WEIGHTS_1` for vertices of more joints. `animation3d.skinWeightsFromGltf` packs every set into the same number of influences for each vertex, 4 or 8, the way a vertex shader reads them: each vertex keeps its largest weights in the order of their size, the joint of the lower index first between equal weights, and they add up to one again. Four influences suit most characters and cost less, and eight keep the faces and hands of detailed characters. Joints that name no joint of the skin and weights that are negative or do not add up to one are refused with a sentence that names the vertex.

## Skinning on the CPU

`weights:skin(pose, skin, positions, skinnedPositions)` bends the positions of a mesh, three floats for each vertex in float buffers, and also its normals with the options `normals` and `skinnedNormals`. It blends the matrices of the joints of each vertex, or their dual quaternions with `dualQuaternions = true`, and spreads a large mesh over the job system. The GPU bends the meshes that draw, so skinning on the CPU serves what needs the bent shape itself, such as the bounds of a posed character, a ray cast against it or a check of the skinning of the GPU.

```lua
local animation3d = require('haylen.animation3d')
local collections = require('haylen.collections')
local gltf = require('haylen.gltf')

local document = gltf.read('models/knight.glb')
local skeleton = animation3d.skeletonFromGltf(document, document.skins[1])
local skin = animation3d.skinFromGltf(document, document.skins[1], skeleton)
local weights = animation3d.skinWeightsFromGltf(document, document.meshes[1], skin, {influences = 4})
local positions = document:readAccessor(document.meshes[1].primitives[1].attributes.POSITION)
local pose = animation3d.newPose(skeleton)
pose:sample(animation3d.clipFromGltf(document, document.animations[1]), 0.4)
pose:computeModelMatrices()
local bent = collections.newFloatBuffer(#positions)
weights:skin(pose, skin, positions, bent, {dualQuaternions = true})
```

## Crowds

A crowd of characters of one model costs one call per frame with a `PoseBatch3D`. Each character of the batch loops a clip at its own time and speed, and `batch:update(dt)` moves every time, poses every character and writes all the palettes into one buffer, the characters one after another, and `instance:setPalette(palettes, first)` hands each instance of the crowd in a [render world](render-worlds.md#skinned-and-morphed-instances) its own palette, which the GPU bends it by. The characters spread over the job system, and characters of one clip share the binding of the clip to the skeleton.

```lua
local animation3d = require('haylen.animation3d')
local collections = require('haylen.collections')
local gltf = require('haylen.gltf')
local scene = require('haylen.scene')

local document = gltf.read('models/villager.glb')
local skeleton = animation3d.skeletonFromGltf(document, document.skins[1])
local skin = animation3d.skinFromGltf(document, document.skins[1], skeleton)
local walk = animation3d.clipFromGltf(document, document.animations[1])
local crowd = animation3d.newPoseBatch(skin)
for index = 1, 500 do
    crowd:add(walk, {time = math.random() * walk.duration, speed = 0.8 + math.random() * 0.4})
end
local palettes = collections.newFloatBuffer(crowd.count * crowd.paletteSize)
local villagers = {}
for index = 1, crowd.count do
    villagers[index] = world:add({mesh = villagerMesh, materials = {cloth}})
end

scene.push({
    update = function(self, dt)
        crowd:update(dt)
        crowd:readPalettes(palettes)
        for index, villager in ipairs(villagers) do
            villager:setPalette(palettes, (index - 1) * crowd.paletteSize + 1)
        end
    end,
})
```

## Animators on nodes

An animator is a [component](nodes.md#components) of a 3D node, of the type `animator3d`, that plays clips on the node and what lies under it. The node trees run every animator of a tree in one call, in the update phase of the frame, so an app with many animated objects writes no update code for them.

- The animator holds the clips that the app gives it with `addClip`, and plays one of them by its name, the property `clip`. A name whose clip the animator lacks waits until a clip of that name joins it.
- The properties `time`, `speed`, `loop` and `paused` work as those of a [player](#players). While no clip plays, they set how the next clip starts. A clip of `'once'` holds its last pose once it ends, unless `holding` is `false`, which lets the bones go back to their rest pose under the layers there.
- `animator:crossfade(clip, {seconds = 0.25})` plays another clip while the one that plays fades out, and with the options `elapsed`, `time`, `from` and `fromTime` it shows any moment between two clips on a paused animator, as a tool that scrubs does.
- `animator:fadeSpeed(speed, seconds)` moves the speed evenly over the seconds, so a walk slows to a stop or turns to play backward without a jump, and the clips that start while it changes take it on.
- The [layers](#layers-of-an-animator) of the animator go over its clip with their weights and masks.
- The `position`, `rotation` and `scale` tracks of the playing clip move the nodes of the subtree of the animator, its own node included, found by their names when the clip starts. A node added later moves once a clip starts again.
- The `visible` tracks of the playing clip show and hide the nodes of the subtree that they name, by steps, so a crossfade follows the playing clip.
- The `weights` tracks of the playing clip set the morph weights of the nodes of the subtree that they name, which the `mesh3d` component of each node takes before the frame draws, so the expressions of a face and the shapes of a model of a glTF file play with its other tracks. A crossfade mixes the weights of its clips, and a node that no clip keys keeps the weights of its mesh. The method `animator:morphWeights(node)` reads the weights of a node as of the last update.
- An animator with a `skeleton` keeps a pose of it. The tracks of its bones move the pose instead of nodes, and the pose computes its model matrices after every update, which skins and [bone attachments](#nodes-that-follow-a-bone) read. Many animators share one skeleton.
- A track whose property is `<component>.<property>`, such as `mesh3d.tint` or `glow.level`, writes that property of the component of the node of the subtree that its target names, found once when the clip starts through the [type registry](../core/types.md), so an update looks up no name and allocates nothing. The component writes the value as `component:set` does, so a mesh takes its new tint before the frame draws, and takes the values of all the tracks of one component together, so two properties that bound each other, such as the angles of a cone, move past the last values of both in one update. A number, a vector, a rotation, a color or a text writes a property that tweens animate, of its kind or a number into an integer, a color of light becomes the color that a property holds, and a boolean writes any property of a boolean that the app can set. A text writes when its key changes. A crossfade moves each property from its value toward the value of the clip before by the share of the fade that is left, while booleans and texts follow the playing clip. A target whose node holds no component of the name keeps a value that `animator:value` reads, and a component that lacks the property, or a property that the keys cannot write, raises an error that names the clip, the component and the property when the clip starts.
- The other tracks of the clip, such as a string of a mood, move nothing by themselves, and `animator:value(target, property)` reads them.
- An app whose `window.redraw` is `onChange` keeps drawing while an animator plays, and so it does while a clip player or a pose batch that Lua made moves.
- The events of the clip and the end of a clip that plays once reach the listeners of `animator:on` once the update phase ends, after every animator of the frame moved, so a listener sees the whole scene where the frame left it.

The function `animation3d.animator(component)` returns the `Animator3D` handle of a component, with the members above. A [state graph](../core/animation.md#state-graphs) plays its states on the handle, whose clips crossfade by the `fade` of each transition, along its `curve` and in step with `sync`, as [crossfades and sync](../core/animation.md#crossfades-and-sync) explain. The clip of the state before plays on without its events and gives way to the new clip over the fade, on the bones of the pose and on the nodes of the subtree, under the layers of the animator. The [blend trees](../core/animation.md#blend-trees) of states blend over the clip of the animator and under its layers, on the bones of the pose and its root motion: the clips that override the pose take each part of each bone by their weights over the weights of the clips that move it, so a bone that a mask leaves out takes the clips beside it, and the clips of `add` add to the pose by their weights after them. The component keeps the name of its clip and the way it plays as its properties, so `node:saveComponents()` saves them. The clips, the layers and the skeleton are objects of the app, not properties, and no file names them, so a loaded animator gets them from the app again. Once its clip joins it, it starts at the time it saved.

```lua
local animation3d = require('haylen.animation3d')
local gltf = require('haylen.gltf')
local nodes3d = require('haylen.nodes3d')
local scene = require('haylen.scene')

local document = gltf.read('models/door.glb')
local tree, door, animator

scene.push({
    enter = function(self)
        tree = nodes3d.tree(scene.world(self))
        door = tree:add({name = 'Door', children = {{name = 'Hinge'}}})
        animator = animation3d.animator(door:addComponent('animator3d', {clip = 'open', loop = 'once'}))
        for _, clip in ipairs(animation3d.clipsFromGltf(document)) do
            animator:addClip(clip)
        end
        animator:on('complete', function() print('The door is open.') end, {owner = self})
    end,
})
```

Setting the clip that an animator plays already changes nothing, so a clip plays again once its `time` goes back to `0`. An attack of `'once'` therefore starts with both, and a second press strikes again from the first frame, with the events of the clip and `'complete'`:

```lua
local animation3d = require('haylen.animation3d')
local assets = require('haylen.assets')
local input = require('haylen.input')
local nodes3d = require('haylen.nodes3d')
local scene = require('haylen.scene')

scene.push({
    enter = function(self)
        local knight = assets.load('models/knight.glb'):instantiate(nodes3d.tree(scene.world(self)))
        self.animator = animation3d.animator(knight:component('animator3d'))
        self.animator.clip = 'idle'
        self.animator:on('complete', function()
            self.animator:crossfade('idle', {seconds = 0.2})
            self.animator.loop = 'loop'
        end, {owner = self})
    end,
    update = function(self, dt)
        if input.pressed('attack') then
            self.animator.clip, self.animator.loop = 'attack', 'once'
            self.animator.time = 0
        end
    end,
})
```

## Layers of an animator

An animator stacks layers over its clip, so a character walks on its base clip, waves with an additive layer of the arm and aims with an override layer of the spine, each with its own weight. Each layer plays a clip of the animator with its own time, speed and loop mode, and goes over the pose in the order the layers joined the animator, after the clip of the animator wrote its bones over the rest pose.

- An override layer, the mode `'override'`, moves each bone of its mask toward its clip by its weight, so a weight of 1 shows the clip alone on those bones and 0.5 halfway between.
- An additive layer, the mode `'additive'`, adds a clip that `clip:toAdditive(reference)` made, as [additive layers](#additive-layers) explain.
- The `mask` names the bones that the layer moves, each with a weight from 0 to 1, and a bone it leaves out keeps what the layers under it wrote. Without a mask the layer moves every bone.
- `animator:fadeLayer(name, weight, seconds)` moves the weight evenly over the seconds, so a wave comes in and goes out without a jump, and a paused animator holds the fade with the clips.
- A layer reports the events of its clip while its weight is above 0, so a walk that is blended to nothing under a run starts no sound of its steps. The end of a clip of `'once'` counts at any weight.
- A layer with `sync = true` plays its clip at the share of one pass of the clip of the animator, so a run layer over a walk keeps the strides together, and a layer of `'once'` with `holding = false` hands the bones back to the layers under it once its clip ends.
- Layers move bones alone. The tracks of nodes follow the clip of the animator.

```lua
animator:addClip(walk)
animator:addClip(wave)
animator.clip = walk.name
animator:addLayer('wave', {clip = wave.name, mode = 'additive', weight = 0, mask = {RightShoulder = 1, RightArm = 1, RightHand = 1}})
animator:fadeLayer('wave', 1, 0.3)
```

A frame that plays the same layers allocates nothing, and a layer binds only the tracks of the bones of its mask, so a layer of an arm costs the tracks of the arm.

## Root motion

A walk that a clip carries across the ground leaves the character behind once the clip wraps, unless the motion of the root bone moves the character instead. The property `rootMotion` of an animator names the root bone, such as the hips, and takes its motion out of the pose in every update: the pose keeps the bone over its rest, and the motion moves and turns the node of the animator.

- The move across the ground always leaves the pose. With `vertical = true` the height leaves it too, as a jump that a physics character carries, while by default the bounce of a walk stays in the pose.
- With `rotation = true`, the default, the turn of the bone around up leaves the pose and turns the node. Each move counts from the heading the bone had before it, so a clip that turns as it walks carries the node along the curve it walks, pass after pass.
- The motion blends as the bones do: the clip of the animator, the clips it crossfades out of by their shares of the pose, and each override layer by its weight and the share of the root bone in its mask. Additive layers carry no motion.
- The node moves in the space of its parent, so the motion grows with the scale of the node and of its parents, as the feet of the character do, and never slides.
- A clip that loops wraps without a jump, however many passes an update covers.

```lua
animator.skeleton = skeleton
animator:addClip(walk)
animator.rootMotion = {bone = 'hips'}
animator.clip = walk.name
```

With `moveNode = false` the animator leaves its node where it is, and `rootDelta` holds the motion of the last update for the app, such as for a [physics character](physics.md#characters), which then walks into walls and up stairs instead of through them.

```lua
local m = require('haylen.math')

animator.rootMotion = {bone = 'hips', moveNode = false}

function Scene:update(seconds)
    local delta = animator.rootDelta
    if delta.seconds > 0 then
        local velocity = character.velocity
        local move = delta.position / delta.seconds
        character.velocity = {move.x, velocity.y, move.z}
        character.rotation = character.rotation * m.fromAxisAngle(m.up(), delta.turn)
    end
end
```

## Groups of animators

An `AnimatorGroup3D` controls animators together, such as the dancers of a crowd that start a dance at once or the parts of a machine that stop together. What the group sets, its clip, pause, speed and its changes, loop mode, holding and time, reaches every animator of the group, and an animator that joins late takes it and joins the clip of the group at the time of the others, so the group moves in step. The [reference](../lua-api/animation3d.md#animatorgroup3d) lists its properties.

```lua
local crowd = animation3d.newAnimatorGroup()
for _, dancer in ipairs(dancers) do
    crowd:add(dancer)
end
crowd.clip = 'dance'
crowd.paused = true
```

## Script nodes

A script node blends override layers of an animator by weights that code works out in every frame, such as a walk and a run by the speed of a character or four directions of a strafe by the direction it moves. `animator:addScriptNode(name, {inputs, evaluate}, {owner})` names its inputs, layers of the animator, and a function that the 3D animation plugin calls once in every frame, before the animators sample their clips, with the animator and the seconds of the frame. The function returns one weight for each input, or for two inputs the share of the second from 0 to 1, and the inputs blend by their shares of the sum over the pose below them. Since the layers override the pose one after another, the node gives each input its weight over the sum of its own and those of the inputs before it, so weights of 1 and 3 show a quarter of the first clip and three quarters of the second. The inputs blend exactly when they share a mask.

```lua
animator:addLayer('walk', {clip = 'walk', weight = 0})
animator:addLayer('run', {clip = 'run', weight = 0})
animator:addScriptNode('gait', {
    inputs = {'walk', 'run'},
    evaluate = function(animator, dt)
        return math.min(self.speed / 6, 1)
    end,
}, {owner = self})
```

A node costs one Lua call in every frame, so a crowd of characters sets the weights of its layers with `animator:fadeLayer` only when what drives them changes, or poses its characters with a [pose batch](#crowds), instead of a script node for each one. C++ adds the same node with `Animation3DPlugin::addScriptNode` and an `animation3d::ScriptNode3D`, whose function writes the weights into a span, without Lua.

## Tracks and blend nodes of plugins

A plugin carries values of its own in the clips of characters through the tracks that it adds to `haylen.animation.Tracks`, and blends the layers of an animator by a rule of its own through the blend nodes that it adds to `haylen.animation.BlendNodes`, the same entries that the animators of 2D play, as the [2D animation guide](../2d/animation.md#tracks-and-blend-nodes-of-plugins) explains with the C++ of both.

A track of a clip of 3D whose `property` is the name of such a track, such as `effects.glow`, keys that track for its `target`, with keys of one to four numbers: `number`, `vec2`, `vec3`, `vec4`, `quat` or `color`. Once in every update, after every animator moved, the animator hands the track the value of each of its targets with the key of the node of the animator and of its tree, so the plugin applies it in one call for each target and character, and it may start another clip or remove an animator there. The tracks of plugins follow the clip of the animator and its crossfade, which mixes the value of a target that both clips key and blends a target that only one of them keys with its rest, the value that the track reports through `getRest` when the clip starts, such as the color that a material has of its own, as a node blends with its bind pose. Once no clip keys a target, the animator hands the track its rest, while layers move bones alone. The animator finds them when a clip starts, so a plugin that adds its track later reaches the clips that start afterwards, and a clip that keys a track of a plugin with words or flags is refused when it joins the animator.

```lua
local glow = animation3d.newTrack({target = 'Aura', property = 'effects.glow', type = 'color', times = {0, 0.5}, values = {0, 0, 0, 1, 1, 0.6, 0.2, 1}})
animator:addClip(animation3d.newClip({name = 'charge', tracks = {glow}}))
animator.clip = 'charge'
```

The `blend` of an animator names a blend node and the override layers whose weights it sets, and its `blendParameter` is the `Vec2` that the node reads, such as the speed of a character in `x`. In every update, before any animator moves, the animator hands the node the weights of those layers as one data view, the node writes a weight from 0 to 1 for each, and a rollback through the snapshots keeps the parameter. A blend node costs no call across the Lua boundary, so it suits a crowd where a [script node](#script-nodes) for each character would cost too much.

```lua
animator:addLayer('walk', {clip = 'walk', weight = 0})
animator:addLayer('run', {clip = 'run', weight = 0})
animator.blend = {node = 'locomotion.walk', layers = {'walk', 'run'}}
animator.blendParameter = m.vec2(speed / 6, 0)
```

## Skeleton modifiers

A skeleton modifier is a step of procedural animation that moves the bones of the pose of an animator after its clips, layers, blend and state graph wrote it: a foot that stands on uneven ground, a head that follows the camera, a hand that holds a rail, a tail that hangs, a gauge that turns with a lever. `animator:addModifier(name, description, {weight, target})` adds one by the `kind` of its description, and the animator runs its modifiers in the order it added them, each over the pose that the ones before it left, so a look at the target can run after the legs stand on the ground and a limit of the joints can run last.

```lua
animator:addModifier('leftLeg', {kind = 'twoBone', upper = 'LeftUpLeg', middle = 'LeftLeg', ['end'] = 'LeftFoot', pole = {0, 0, 1}}, {target = leftStep})
animator:addModifier('look', {kind = 'lookAt', bones = {'Spine2', 'Neck', 'Head'}, maxAngle = 1.2}, {target = camera, weight = 0.8})
animator:addModifier('neck', {kind = 'limitRotation', bones = {Neck = {cone = 0.6, minTwist = -0.8, maxTwist = 0.8}}})
```

The built-in kinds solve inverse kinematics and constrain joints. A limb of two bones bends analytically with `twoBone`, with the middle joint toward a pole. Longer chains reach with `ccd`, which turns each joint toward the target in turn within the limits of its joints, with `fabrik`, which moves the joints back and forth and keeps every length, or with `jacobian`, which turns every joint at once by damped least squares so a spine bends as one. These three take a `pole` too, the side that their joints bend toward, which a chain that lies straight needs to reach a target on its own line. A tail or a tentacle lies along a smooth curve to its target with `spline`. Hair, tails and the folds of clothes swing with `springBones`, which lag behind a move, sway back to the pose of the clips, fall by gravity and stay out of spheres and capsules on the body. The feet of a character stand on steps and slopes with `footPlacement`, which casts a ray down from above each foot, reaches the ground with each leg as `twoBone` does, turns each foot to lie on the ground and drops the hips for the lowest foot. An avatar in XR moves its hands with the hands of the person through `trackedHand`, which turns each finger bone along the tracked joints and brings the wrist, with the arm, to the tracked wrist. The whole avatar follows the person through `trackedBody`, which turns each bone as the person turned the joint from the pose of a T, whatever the rest pose and the axes of the skeleton are, and `trackedFace` turns the bones of a face, such as a jaw, the eyelids and the eyes, by the expressions of the person. `lookAt` turns a list of bones so the forward of a source bone points at the target, which turns a head as well as it aims a weapon held in a hand. `copyTransform` and `convertTransform` drive one bone from another or from the target, `limitRotation` keeps joints within a cone of swing and a range of twist, `limitAngularVelocity` eases sudden turns in, and `twistDistribution` spreads the twist of a wrist along the forearm. The [reference](../lua-api/animation3d.md#kinds-of-skeleton-modifiers) lists the keys of each kind.

A target is a node, which places it at every update while the node lives, or a place in the world that the app moves. The modifiers work in the space of the skeleton, which is the space of the node of the animator, so a character that walks and turns keeps its feet on the target. The weight of a modifier mixes what it writes with the pose before it, and `animator:fadeModifier(name, weight, seconds)` moves it evenly, so a foot leaves the ground in a jump and comes back on landing without a jump of the pose. The modifiers move a pose of their own that starts in every update from what the clips wrote, so they never build on what they wrote before, and a character without a clip still looks at its target. While an animator holds modifiers, only the clips and the modifiers write the bones of its pose. A modifier that fails stops the app with its error and gives the pose back as the clips wrote it last. They run on the frame thread after the update phase of the node trees and before the nodes that follow a bone, since they read nodes and the modifiers of scripts run Lua. A modifier binds to the skeleton of its animator, so a new skeleton that lacks one of its bones is refused, and it belongs to one animator, so a clone of the node holds none, and C++ that adds one modifier to a second animator gets an error until the first one removes it or ends.

A script adds a kind of its own with `animation3d.addModifierKind(name, factory, {owner})`, whose factory makes the table of each modifier from its description, and whose `apply(pose)` moves a `ModifierPose3D` with the local and model transforms of the bones. A kind of a script costs one Lua call for each modifier in every update, so a crowd keeps to the built-in kinds. C++ that compiles with the engine adds kinds to the registry `Animation3DPlugin::getSkeletonModifiers()` with a function that makes a `SkeletonModifier3D` from a description, and [plugins of any language](#modifiers-of-plugins) add theirs through the plugin contract, so a description names every kind the same way. The ground that `footPlacement` and `pose:castGround` stand on is the source-only service `animation3d::Ground3D`, which the 3D physics plugin provides from the bodies of the physics world of each tree, so a plugin with a ground of its own, such as a terrain without bodies, provides the service in its place and every modifier stands on it.

```lua
animation3d.addModifierKind('plant', function(description)
    return {
        apply = function(pose)
            pose:setModelTransform(description.bone, pose.target)
        end,
    }
end, {owner = self})
animator:addModifier('plant', {kind = 'plant', bone = 'RightHand'}, {target = railGrip})
```

### Modifiers of plugins

A plugin with an engine part adds a kind to the registry `haylen.animation3d.SkeletonModifiers3D` of the [plugin contract](../tools/contract.md) from any language that calls C, such as a solver of a studio or the poses of a motion capture suit. The name of the kind starts with the id of the plugin and a dot. The plugin implements the interface `SkeletonModifier3D`, whose `create` makes a modifier from the description and answers its number, which every other function takes. `bind` finds the bones of the modifier in the skeleton, and `apply` moves them in every update through a `ModifierPose3D` with the transforms of the bones, the target, the ground under the character and the hands, the body and the face that XR tracks. The skeleton and the pose are valid during the call alone. This kind moves a bone toward the target by a share of the way in every update. Its struct `DriftSettings` reads the name `bone` and the number `share` from the JSON of the description and keeps the index of the bone. It leaves out the functions that it has no use for, such as `reset` and `isMoving`:

<!-- example
struct DriftSettings {
    std::string bone;
    float share = 0.0F;
    int index = 0;

    static DriftSettings read(const haylen::core::Variant& description);
};
class Drift;
extern Drift drift;
extern HaylenObject modifiersObject;
extern HaylenOwner owner;
struct StudioPlugin {
    void start(haylen::core::Engine& engine);
};
-->
```cpp
#include <unordered_map>

#include "haylen/3d/animation/SkeletonModifier3DProvider.hpp"
#include "haylen/3d/animation/SkeletonModifiers3DClient.hpp"
#include "haylen/core/Engine.hpp"

class Drift final : public haylen::animation3d::SkeletonModifier3DProvider {
  public:
    std::uint64_t create(const haylen::animation3d::SkeletonModifier3DClient::Options& options) override {
        drifts.emplace(++last, DriftSettings::read(options.description));
        return last;
    }

    void bind(std::uint64_t modifier, haylen::animation3d::Skeleton3DClient skeleton) override {
        DriftSettings& drift = drifts.at(modifier);
        drift.index = skeleton.findBone(drift.bone);
    }

    void apply(std::uint64_t modifier, haylen::animation3d::ModifierPose3DClient pose) override {
        const DriftSettings& drift = drifts.at(modifier);
        haylen::animation3d::Skeleton3DClient::Transform bone = pose.getModelTransform(drift.index);
        bone.position = haylen::math::Vec3::lerp(bone.position, pose.getTarget().position, drift.share);
        pose.setModelTransform(drift.index, bone);
    }

    void destroy(std::uint64_t modifier) noexcept override {
        drifts.erase(modifier);
    }

  private:
    std::unordered_map<std::uint64_t, DriftSettings> drifts;
    std::uint64_t last = 0;
};

void StudioPlugin::start(haylen::core::Engine&) {
    const haylen::animation3d::SkeletonModifiers3DClient modifiers(modifiersObject);
    modifiers.add("studio.drift", drift.getClient(), owner);
}
```

```lua
animator:addModifier('drift', {kind = 'studio.drift', bone = 'RightHand', share = 0.5}, {target = railGrip})
```

A modifier that keeps values between updates, such as the swing of a chain, writes them in `save` and takes them back in `restore`, which go together, so the character [rolls back](#rolling-an-animator-back) with the rest of the game, and it answers `isMoving` with `true` while it swings on. A failure of a function reaches the app with the words of the plugin, and the character keeps the pose of its clips. Once the kind is removed or its owner ends, its modifiers move nothing, and the plugin lets go of those that are left.

### Animators from plugins

Plugins of every language that calls C work on the characters of an app through three more services of the plugin contract:

| Service | What it does |
| --- | --- |
| `haylen.animation3d.Animators3D` | Reaches the animator of a node by the keys of its tree and its node, as `haylen.nodes.Trees` names them. |
| `haylen.animation3d.Skeletons3D` | Makes a skeleton from its bones, each after its parent. |
| `haylen.animation3d.Clips3D` | Makes a clip from its tracks and events in memory, such as a take of a motion capture or the face that a voice drives. |

The service `Animators3D` gives the animator its skeleton and its clips, crossfades between them, adds, fades and removes layers and modifiers, sets the blend and its parameter, moves the speed evenly with `fadeSpeed`, and takes the [root motion](#root-motion) out of the pose. It also makes the player of a [state graph](../core/animation.md#state-graphs-from-plugins), hands over the bones and reads the whole pose in one call. The name of the clip, the time and the speed are properties of the component `animator3d`, which `haylen.nodes.Trees` sets, and `listenComponent` of that service hears its [events](../core/plugins.md#events-of-components).

This plugin plays a take that it recorded. The animator keeps the clip, so the plugin lets go of its handle at once:

<!-- example
struct Take {
    std::vector<float> times;
    std::vector<float> rotations;
};
extern HaylenObject clipsObject;
extern HaylenObject animatorsObject;
extern HaylenOwner owner;
struct StudioPlugin {
    void play(std::uint64_t tree, std::uint64_t node, const Take& take);
};
-->
```cpp
#include "haylen/3d/animation/Animators3DClient.hpp"
#include "haylen/3d/animation/Clips3DClient.hpp"

void StudioPlugin::play(std::uint64_t tree, std::uint64_t node, const Take& take) {
    using Clips = haylen::animation3d::Clips3DClient;
    const Clips clips(clipsObject);
    const HaylenAnimation3DClips3DTrack head = Clips::Track::toC({
        .target = "Head",
        .property = "rotation",
        .type = Clips::KeyType::Quat,
        .interpolation = haylen::animation::Interpolation::Linear,
        .times = take.times,
        .values = take.rotations,
    });
    const HaylenHandle clip = clips.create(owner, {.name = "take", .tracks = {&head, 1}});

    const haylen::animation3d::Animators3DClient animators(animatorsObject);
    animators.addClip(tree, node, clip);
    animators.crossfade(tree, node, "take", {.seconds = 0.2F});
    clips.release(clip);
}
```

The function `readPose` writes ten floats for each bone into a view of memory: the position, the rotation as a quaternion and the scale, in the space of the parent of each bone or of the skeleton. It allocates nothing, so a plugin reads the pose of a character in every frame, such as to send it to another machine. The clips write the pose again in every update, so a plugin that moves bones adds a [modifier](#modifiers-of-plugins).

Scripts and plugins share skeletons and clips. The function `getInstance` of both services hands an object to scripts as the `Skeleton3D` or the `Clip3D` that they know, and `fromInstance` takes one of a script or of a model.

## Rolling an animator back

A simulation that rolls back, such as a game of rollback over the network, adds each animator to the [snapshots](../lua-api/snapshots.md) as a part. The snapshots keep, for every step, the clip that the animator names, how the next clip starts, the time of its clip, a change of its speed, the clips that it crossfades out of with their times and their fades with their curves, whether a clip that plays once holds its last pose, the weight, the fade and the time of each layer, and the clips of the blend trees that a state graph blends with their weights and times, and a restore takes them back without the events between, starting the clip again only when another one plays. The next update writes the pose and the nodes of that state, and the steps after the restore pass the same events as the first time. A restore takes back the weights and players of the layers that the app added and never adds or removes one, so an animator with other layers refuses the state. The snapshots keep the weight and the fade of each skeleton modifier and what a modifier keeps between updates, such as the rotations that a limit of speed catches up from, and an animator with other modifiers refuses the state too.

```lua
local snapshots = require('haylen.snapshots')

snapshots.add('hero', animator, {owner = self})
```

C++ joins an animator through `core::StatePart<animation3d::Animator3D>`, which keeps the states of the steps without allocating once each one grew to its size.

## Nodes that follow a bone

A bone attachment is a component of the type `boneAttachment3d` that places its node at a bone of a pose, so a sword follows a hand or a hat follows a head. In the late phase of the frame, after every animator moved, it finds the nearest animator above its node, or the one of the node that `target` names, and places the node where the bone of the pose of that animator stands, moved and turned by its offset in the space of the bone. The node may lie anywhere under the animator, or anywhere in the tree with a `target`, since the attachment works through the space of its parent. A clip that scales the bone to zero to hide it hides the node with it, until the bone has a size again.

| Property | Kind | Default | Meaning |
| --- | --- | --- | --- |
| `target` | string | `''` | The path of the node with the animator, looked for from the nearest node above and then from the roots. An empty text takes the nearest animator above the node. |
| `bone` | string | `''` | The name of the bone in the skeleton of the animator. |
| `offsetPosition` | vec3 | `{0, 0, 0}` | How far the node lies from the bone, in meters in the space of the bone. |
| `offsetRotation` | quat | no turn | How the node turns from the bone. |
| `followPosition`, `followRotation`, `followScale` | boolean | `true` | Which parts of the bone the node takes. It keeps its own value of the others, such as a camera that rides on a head without its turns. |

An attachment whose animator has no skeleton, or whose skeleton has no bone of its name, leaves its node where it is and logs once which node and bone it misses.

A clone of a node copies its animator and its attachments. The animator of the copy shares the clips and the skeleton of the original, takes a pose of its own from the pose of the original and goes on from the time of the original, and the attachments of the copy follow the bones of that pose. So one character set up once becomes a crowd of characters that move on their own.

```lua
local animation3d = require('haylen.animation3d')
local gltf = require('haylen.gltf')
local m = require('haylen.math')
local nodes = require('haylen.nodes')
local nodes3d = require('haylen.nodes3d')

local document = gltf.read('models/knight.glb')
local nodesWorld = nodes.newWorld()
local tree = nodes3d.tree(nodesWorld)
local knight = tree:add({name = 'Knight', children = {{name = 'Sword'}}})
local animator = animation3d.animator(knight:addComponent('animator3d', {clip = 'walk'}))
animator.skeleton = animation3d.skeletonFromGltf(document, document.skins[1])
animator:addClip(animation3d.clipFromGltf(document, document.animations[1]))
knight:find('Sword'):addComponent('boneAttachment3d', {bone = 'RightHand', offsetPosition = m.vec3(0, 0.1, 0)})

for index = 1, 20 do
    local copy = knight:clone()
    copy.x = index * 2
    animation3d.animator(copy:component('animator3d')).time = index * 0.05
end
```

## Morph targets

A morph target is a shape of a mesh: the difference that it adds to the positions, normals and tangents of the vertices, such as a smile, a blink or a dent. The weights of a mesh blend its targets over its base shape, each target times its weight, and a track of `weights` animates them. A weight may lie below zero or above one, which reaches past a target, as glTF allows.

`animation3d.morphTargetsFromGltf` reads the targets of a primitive of a glTF mesh. Each target keeps only the vertices it moves, so a face of fifty targets that each move a few hundred of its vertices takes little memory. A target takes its name from the `targetNames` that the `extras` of the mesh list, which the tools that export glTF write, and `targets:find(name)` finds a target by it, the first one where several targets of a file share a name. `targets:apply(weights, positions, morphedPositions)` blends the targets on the CPU, with normals and tangents that become unit vectors again, for what needs the morphed shape itself, such as its bounds or a check of the morphing of the GPU.

```lua
local animation3d = require('haylen.animation3d')
local collections = require('haylen.collections')
local gltf = require('haylen.gltf')

local document = gltf.read('models/face.glb')
local primitive = document.meshes[1].primitives[1]
local targets = animation3d.morphTargetsFromGltf(document, document.meshes[1])
local positions = document:readAccessor(primitive.attributes.POSITION)
local weights = collections.newFloatBuffer(targets.targetCount)
weights[targets:find('smile')] = 0.8
local morphed = collections.newFloatBuffer(#positions)
targets:apply(weights, positions, morphed)
```

## Face expressions

Face tracking on phones and headsets reports the face of a person as the weights of 52 blend shapes with fixed names, such as `jawOpen`, `eyeBlinkLeft` and `mouthSmileRight`. Artists give the morph targets of faces the same names, so the weights that tracking reports drive the targets of a model of the same names without a table of their own. `animation3d.faceExpressions` lists the 52 names, and `targets:find` finds the target of each.

```lua
local animation3d = require('haylen.animation3d')
local gltf = require('haylen.gltf')

local document = gltf.read('models/face.glb')
local targets = animation3d.morphTargetsFromGltf(document, document.meshes[1])
local covered = 0
for _, expression in ipairs(animation3d.faceExpressions) do
    if targets:find(expression) then
        covered = covered + 1
    end
end
print(covered .. ' of ' .. #animation3d.faceExpressions .. ' expressions have a target.')
```

A session of XR with the feature `faceTracking` tells the weights by the same names in `session.face.expressions`, as the [guide of the input of XR](../xr/input.md#the-body-and-the-face) describes, so a face with morph targets follows the person through the weights of its mesh component. A face that bones move takes the skeleton modifier `trackedFace` instead.

```lua
function Scene:update(dt)
    local face = self.session.face
    if not face.tracked then
        return
    end

    for name, weight in pairs(face.expressions) do
        local target = self.targets:find(name)
        if target then
            self.weights[target] = weight
        end
    end
    graphics3d.setMorphWeights(self.head, self.weights)
end
```

## Timelines

A timeline is the sequence of a cinema scene, such as a cutscene or an intro: the clips that characters play, the cuts between cameras, the sounds, the events and the keys of properties, laid out over the time of the scene. A `.timeline` file holds it as JSON, and [`animation3d.newTimeline`](../lua-api/animation3d.md#animation3dnewtimelinedescription) reads it, or a table of the same keys. Every node of a timeline is a path of names under a root, so one timeline plays on any copy of the stage it was made for.

```json
{
    "name": "entrance",
    "duration": 6,
    "clips": [{"node": "hero", "segments": [{"start": 0, "duration": 3, "clip": "walk"}, {"start": 2.6, "duration": 3.4, "clip": "wave", "ease": "sineInOut"}]}],
    "cameras": [{"time": 0, "node": "cameras/wide"}, {"time": 3, "node": "cameras/close"}],
    "sounds": [{"start": 0, "duration": 3, "node": "hero", "sound": "audio/steps.ogg"}],
    "events": [{"time": 5.5, "name": "title"}],
    "properties": [
        {"node": "door", "property": "rotation", "keys": [{"time": 1, "value": [0, 0, 0, 1]}, {"time": 2, "value": [0, 0.7071, 0, 0.7071], "ease": "cubicOut"}]},
        {"node": "lamp", "property": "light3d.intensity", "keys": [{"time": 0, "value": 0}, {"time": 2, "value": 5}]}
    ]
}
```

A timeline player plays a timeline on the nodes under a root, which [`animation3d.newTimelinePlayer`](../lua-api/animation3d.md#animation3dnewtimelineplayertimeline-root-options) makes. The player finds every node, animator, clip, component and property once, as it starts, and refuses a timeline that names something the stage lacks with a sentence that names it. Each update moves the time of the player and shows the timeline at that time:

- Each animator of a clip track pauses and shows the clip of the segment at that time, from the offset of the segment at its speed, so the timeline owns its time. Before its first segment, it shows the start of that segment, and after a segment ends, it holds the last pose of that segment until the next one starts.
- Two segments of one node that overlap crossfade over their overlap, from the clip of the first to the clip of the second along the `ease` of the second, on the bones and on the nodes that the clips move. The wave of the example takes over from the walk through 0.4 seconds, and a scrub shows any moment of it.
- Each track of keys writes its property where its value changed, along the easing curve of each key, or holds a key until the next one with the interpolation `step`. The position, rotation, scale and visibility of the node are properties of the track, and so is any property of a component that its type can write, such as `sound3d.volume` or `light3d.intensity`. A component takes the values of all its tracks together, so the two angles of a cone jump from one key to another even where the inner angle of one key is wider than the outer angle of the other.
- The camera of the player is the camera node of the cut at that time, which the app draws the world through, and each change of it reaches the listeners of `'cameraCut'` with the camera node, so an app switches its view, its depth of field or the listener of its audio where the sequence cuts.
- A sound plays while the time plays forward through its segment, from the `offset` of the segment, and stops once the time leaves it. Its component then takes back the `sound` and the `startAt` that it had before, besides one that the app set while the segment played.
- The events the time passed reach the listeners of `'event'`, and a timeline that plays once reports `'complete'` at its end.

Setting the time of a player shows the timeline at that time at once, without the events between, as a scrub of a tool does, so an editor drags the time of a player and the stage follows. A time set and a pause stop the sounds that play, and the next update that plays forward goes on with each sound from the point that matches the time, at the pitch of its component, so a sequence entered in its middle sounds as one played from its start. A sequence that plays backward is silent. Keep the player in a field while its sequence plays: a player that nothing holds ends, and the sounds that it plays end with it, besides a sound that another player or the app began again since. The app updates a player in the update of its scene, before the animators of the nodes sample their clips in that frame, and an app that redraws on change draws while a player moves. An editor of scenes changes a timeline while it plays with [`timeline:replace`](../lua-api/animation3d.md#timelinereplacedescription), which moves each player of it to the new one at the time it reached. In development, a saved `.timeline` file reloads into the timeline that every load of the file shares, and each player of it moves to the new timeline at the time it reached, while a file that some player cannot play fails the reload and leaves every player as it was.

This scene plays the sequence above on a [prefab](nodes.md), a saved tree of nodes, whose root holds the nodes `hero`, `door`, `lamp` and `cameras`:

```lua
local animation3d = require('haylen.animation3d')
local assets = require('haylen.assets')
local graphics3d = require('haylen.graphics3d')
local nodes3d = require('haylen.nodes3d')
local scene = require('haylen.scene')

scene.push({
    enter = function(self)
        self.stage = nodes3d.tree(scene.world(self)):instantiate(assets.load('cinema/stage.prefab'))
        self.player = animation3d.newTimelinePlayer(animation3d.newTimeline('cinema/entrance.timeline'), self.stage)
        self.player:on('event', function(event) print('Show the title at ' .. event.time .. ' seconds.') end, {owner = self})
    end,
    update = function(self, dt)
        self.player:update(dt)
    end,
    render = function(self)
        graphics3d.render(graphics3d.renderWorld(scene.world(self)), graphics3d.camera(self.player.camera:component('camera3d')))
    end,
})
```

### Timelines from plugins

Plugins of every language that calls C make and play timelines through two services of the plugin contract, with the same rules and words as scripts:

| Service | What it does |
| --- | --- |
| `haylen.animation3d.Timelines3D` | Makes a timeline from the JSON of a [`.timeline`](../lua-api/animation3d.md#animation3dnewtimelinedescription) file, replaces its content while it plays and tells its name, its length and everything that it holds. |
| `haylen.animation3d.TimelinePlayers3D` | Plays a timeline on the nodes under a root: it plays, pauses, stops, moves to a time, sets the speed and the loop, tells where it stands with the camera of the moment and calls listeners on events, on the end and on each cut. |

This plugin plays a cutscene and draws through the camera of the moment. A player plays once at the speed 1 until `setLoop` and `setSpeed` say otherwise, and it moves only when its owner calls `update`, once in each update of the game and before the animators move, such as in a hook of the stage `haylen.stage.preUpdate`:

<!-- example
extern HaylenHandle scene;
extern std::uint64_t camera;
extern HaylenObject timelinesObject;
extern HaylenObject playersObject;
extern HaylenOwner owner;
struct StudioPlugin {
    void playScene(std::uint64_t tree, std::uint64_t stage, std::string_view document);
    void preUpdate(float deltaSeconds);
};
-->
```cpp
#include "haylen/3d/animation/TimelinePlayers3DClient.hpp"
#include "haylen/3d/animation/Timelines3DClient.hpp"

void StudioPlugin::playScene(std::uint64_t tree, std::uint64_t stage, std::string_view document) {
    const haylen::animation3d::Timelines3DClient timelines(timelinesObject);
    const HaylenHandle timeline = timelines.create(owner, {.document = document});
    scene = haylen::animation3d::TimelinePlayers3DClient(playersObject).create(owner, {.timeline = timeline, .tree = tree, .root = stage});

    // The player keeps the timeline, so the plugin lets go of it.
    timelines.release(timeline);
}

void StudioPlugin::preUpdate(float deltaSeconds) {
    const haylen::animation3d::TimelinePlayers3DClient players(playersObject);
    players.update(scene, deltaSeconds);
    camera = players.getState(scene).camera;
}
```

An editor of cutscenes keeps the handle of the timeline. It moves the player with `setTime` while the person drags the time, and hands `replace` the whole description after each change. A description that the stage cannot play fails with the sentence that names what is missing and leaves the timeline as it was.

A tool that shows a timeline reads it back, also one that a file made. The functions `getClips`, `getCameras`, `getSounds`, `getEvents` and `getProperties` hand over each part in the order of the timeline, and `getKeys` the keys of one property by its place among them, with the values as the JSON of the file:

<!-- example
extern HaylenObject timelinesObject;
struct StudioPlugin {
    static void hearCut(void* user, const void* item);
    void drawCut(double time, std::string_view node);
    void drawCuts(HaylenHandle timeline);
};
-->
```cpp
#include "haylen/3d/animation/Timelines3DClient.hpp"
#include "haylen/core/ContractStruct.hpp"

void StudioPlugin::hearCut(void* user, const void* item) {
    const auto cut = haylen::core::ContractStruct::read<haylen::animation3d::Timelines3DClient::Camera>(item);
    static_cast<StudioPlugin*>(user)->drawCut(cut.time, cut.node);
}

void StudioPlugin::drawCuts(HaylenHandle timeline) {
    haylen::animation3d::Timelines3DClient(timelinesObject).getCameras(timeline, {.write = &StudioPlugin::hearCut, .user = this});
}
```

Scripts and plugins share timelines and players. The function `getInstance` of both services hands an object to scripts as the `Timeline3D` or the `TimelinePlayer3D` that they know, and `fromInstance` takes one of a script, so a plugin scrubs a cutscene of the app. The function `getValue` of `haylen.assets.Assets` gives the timeline of a `.timeline` file.

## Performance

Sampling, posing, palettes, skinning and morphing run in C++, and nothing allocates once their buffers exist. The animators of a tree move their clips and write their poses on the job system once 16 or more of them move, while the nodes and tracks of plugins they move, their root motion and their events take their turns on the frame thread in the order of the animators, after the blend nodes of every animator set their weights, so no Lua runs on a worker. Animators that play one clip of one skeleton at the same time, without a crossfade or a layer, share one pose, which the first of them writes and the others copy, so a crowd that walks in step poses its skeleton once. The command `haylen engine bench --suite animation3d` measures a clip of 64 bones, a pose with its palette, a crowd of 500 characters of 64 joints on one thread and on the job system, and 10 thousand vertices skinned with matrices and with dual quaternions.

## From C++

The C++ types live in `haylen/3d/animation/`, in the namespace `haylen::animation3d`: `Track3D`, `Clip3D`, `ClipPlayer3D`, `Skeleton3D`, `Pose3D`, `PoseSampler3D`, which binds a clip to a skeleton once for many characters, `Skin3D`, `SkinWeights3D`, `Skinning3D`, `PoseBatch3D`, `MorphTargets3D`, whose targets the enum `xr::Face::Expression` names for faces, and `Humanoid3D` with `BoneMap3D` and the `Clip3D::Retargeting` options of `Clip3D::retargeted`, while the loop modes, the interpolations, the modes of layers, the events and the state graphs are the shared types `animation::Loop`, `animation::Interpolation`, `animation::LayerMode`, `animation::Event` and `animation::StateGraph` of `haylen/animation/`. The handle `Animator3D` wraps the `nodes::Component` of an animator, whose type `animation3d::Animation3DPlugin::getAnimatorType()` returns, next to `getBoneAttachmentType()`, its `addLayer` takes an `Animator3D::Layer` with its `animation::LayerMode`, its `setRootMotion` takes an `Animator3D::RootMotion` and its `getRootDelta` returns an `Animator3D::RootDelta`, its `addModifier` takes a `std::shared_ptr<SkeletonModifier3D>`, such as a `TwoBoneIk3D`, `CcdIk3D`, `FabrikIk3D`, `JacobianIk3D`, `SplineIk3D`, `SpringBones3D`, `FootPlacement3D`, `TrackedHand3D`, `LookAt3D`, `CopyTransform3D`, `ConvertTransform3D`, `LimitRotation3D`, `LimitAngularVelocity3D` or `TwistDistribution3D` made from its `Settings`, or a class of the app that derives `SkeletonModifier3D` and moves the `ModifierPose3D` that its `apply` receives, its `onEvent` and `onComplete` connect slots to its events, and its nested `StateGraphTarget` is the target of a state graph player, while an `AnimatorGroup3D` controls many animators together. A `Timeline3D` reads with `Timeline3D::read` from a `core::JsonReader`, and the plugin adds the asset type `timeline3d`, which reads `.timeline` files into a `std::shared_ptr<Timeline3D>` and reloads a changed file through `Timeline3D::replace`. A `TimelinePlayer3D` takes the timeline, the root `nodes3d::Node3D` and the `nodes::ComponentTypes` of the nodes plugin, whose `eventFired` and `completed` signals report what it passes, and `Animation3DPlugin::track` keeps the frames of an app that redraws on change while it moves. A clip is shared data, so players hold it as a `std::shared_ptr<const Clip3D>`, and its sample writes into a span of floats with a cursor for each track. Sampling allocates nothing, and an update of a player allocates nothing once its events of one update fit what earlier updates held. The functions that make clips, skeletons, skins, skin weights and morph targets of a glTF document refuse what the file gives wrong with the `gltf::GltfReadError3D` of the reader, whose `Problem` names the kind of mistake, and refuse a wrong call, such as an index that the document lacks or a skeleton of another skin, with `std::out_of_range` or `std::invalid_argument`.

```cpp
#include <memory>
#include <vector>

#include "haylen/3d/animation/ClipPlayer3D.hpp"
#include "haylen/3d/gltf/GltfReader3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Log.hpp"

const haylen::gltf::GltfDocument3D document = haylen::gltf::GltfReader3D::read(engine.getPackage(), "models/robot.glb");
auto walk = std::make_shared<const haylen::animation3d::Clip3D>(haylen::animation3d::Clip3D::fromGltf(document, 0));
haylen::animation3d::ClipPlayer3D player(walk, {.loop = haylen::animation::Loop::Loop, .speed = 1.2F});
player.eventFired.connect([](const haylen::animation::Event& event) { haylen::core::Log::info("{}", event.name); });
player.update(1.0F / 60.0F);
const std::span<const float> values = player.getValues();
```
