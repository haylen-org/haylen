# 📖 `haylen.animation2d`

The module `haylen.animation2d` plays frame animations on sprites and crowds, skeletal and cutout animation on poses of skeletons, and procedural motion on chains, and it packs atlases at run time. The [animation guide](../2d/animation.md) explains which player suits which need and how frame data, skeletons, poses and chains work, and the state graphs and the loop modes that every animation object shares come from [`haylen.animation`](animation.md).

```lua
local animation2d = require('haylen.animation2d')
```

## Functions

The module has these functions. Each one is described in the section of what it makes.

| Function | Returns | Section |
| --- | --- | --- |
| [`animation2d.fromGrid(texture, options)`](#animation2dfromgridtexture-options) | A sprite animation cut from a grid | [SpriteAnimation2D](#spriteanimation2d) |
| [`animation2d.fromFrames(texture, frames, options)`](#animation2dfromframestexture-frames-options) | A sprite animation of a list of frames | [SpriteAnimation2D](#spriteanimation2d) |
| [`animation2d.newSpriteAnimator(sprite)`](#animation2dnewspriteanimatorsprite) | A sprite animator that shows its frames on a sprite | [SpriteAnimator2D](#spriteanimator2d) |
| [`animation2d.newAnimatedBatch(texture, animations)`](#animation2dnewanimatedbatchtexture-animations) | A batch of animated sprites | [AnimatedBatch](#animatedbatch2d) |
| [`animation2d.newSkeleton(description, atlas)`](#animation2dnewskeletondescription-atlas) | A skeleton | [Skeleton2D](#skeleton2d) |
| [`animation2d.newPose(skeleton, options)`](#animation2dnewposeskeleton-options) | A pose of a skeleton in its rest pose | [Pose2D](#pose2d) |
| [`animation2d.animator(component)`](#animation2danimatorcomponent) | The handle of an animator component of a node | [Animator2D](#animator2d) |
| [`animation2d.newClipPlayer(skeleton, clip, options)`](#animation2dnewclipplayerskeleton-clip-options) | A player of one clip | [ClipPlayer2D](#clipplayer2d) |
| [`animation2d.newBoneMask(skeleton, weights)`](#animation2dnewbonemaskskeleton-weights) | A mask of the bones of a skeleton | [BoneMask2D](#bonemask2d) |
| [`animation2d.addModifierKind(name, factory, options)`](#animation2daddmodifierkindname-factory-options) | The connection of a kind of skeleton modifier | [SkeletonModifier2D](#skeletonmodifier2d) |
| [`animation2d.modifierKinds()`](#animation2dmodifierkinds) | The names of the kinds of skeleton modifiers | [SkeletonModifier2D](#skeletonmodifier2d) |
| [`animation2d.newAtlasBuilder()`](#animation2dnewatlasbuilder) | An empty atlas builder | [AtlasBuilder](#atlasbuilder2d) |
| [`animation2d.newChain(options)`](#animation2dnewchainoptions) | A chain of segments | [Chain](#chain2d) |

### Frame data

Every frame of a sprite animation holds these fields, in pixels of its untrimmed frame:

| Field | Meaning |
| --- | --- |
| `pivot` | The point the frame stands on, which a sprite animator gives its sprite in place of `pivotX` and `pivotY`. |
| `boxes` | Named rectangles, such as hitboxes and hurtboxes, which [`animator:box`](#animatorboxname) places in the world. |
| `points` | Named points, such as a hand or a muzzle, which [`animator:point`](#animatorpointname) places in the world. |
| `events` | Names that the `event` event of [`animator:on`](#animatoronevent-listener-options) reports when the animation enters the frame. |
| `ticks` | The length of the frame in fixed steps, for animations that advance with [`animator:step`](#animatorstepticks). Every frame of an animation counts ticks or none does, which otherwise raises `Every frame of an animation counts ticks, or none does.` |

The function `animation2d.fromFrames` takes frame data as tables, `anim:addEvent` adds events in code, and `anim:frameData`, `atlas:frame` and `animator:box` read it back. Atlases read frame data from their slices, as [atlas files](#atlas-files) describe.

The `loop` of a sprite animation and of the options of a clip player and an animator is one of the [loop modes](animation.md#loop-modes) of `haylen.animation`: `'loop'`, `'once'` or `'pingPong'`.

### Atlas files

A sprite atlas is a JSON file in the hash or array layout, with frame tags and slices, together with the image it describes. Load it with the `spriteAtlas2d` asset type of [`haylen.assets`](assets.md). The type has no file extension of its own, so always name it. The result is a [`SpriteAtlas2D`](#spriteatlas2d).

The optional options table takes the texture options `filter` (`'nearest'`, `'linear'` or `'pixelArt'`, by default the filter of the app), `wrap` (`'clamp'`, `'repeat'` or `'mirror'`, default `'clamp'`) and `mipmaps` (`false` by default with the filter `'nearest'` and otherwise `true`). Mipmaps keep smaller copies of the image for frames drawn far smaller than they are painted, such as a crowd. Any other key raises `Unknown option "<key>".` The atlas image shares the texture cache, so `atlas.texture` is the same texture that `assets.texture` returns for that image with the same options. The call `assets.loadAsync('ui/hero.json', 'spriteAtlas2d'):await()` loads it without blocking, inside a coroutine.

```lua
local assets = require('haylen.assets')

local atlas = assets.load('ui/hero.json', 'spriteAtlas2d')
local smooth = assets.load('ui/hero.json', 'spriteAtlas2d', {filter = 'linear'})
```

The JSON file supports these fields:

| Field | Meaning |
| --- | --- |
| `frames` | Either an object from frame name to frame (hash layout) or a list of frames with a `filename` each (array layout). |
| `frames[].frame` | The required rectangle `{x, y, w, h}` of the frame in the image, which has an area and lies inside the image. Any other rectangle raises `The frame "<name>" of the atlas must lie inside its image of <width> by <height> pixels, with an area.`, since it would draw pixels the image does not hold. |
| `frames[].rotated` | Must be absent or `false`. Rotated frames raise `Rotated atlas frames are not supported. Disable rotation in the packer.` |
| `frames[].spriteSourceSize`, `frames[].sourceSize` | Trim data. When both are present, the frame remembers where the trimmed rectangle sits inside the original frame, so pivots stay still while the animation plays. |
| `frames[].duration` | The frame duration in milliseconds. Frames without it last 100 milliseconds. |
| `frames[].data` | The user data of the frame, which names its [events](#frame-data) separated by commas, such as `"swing, whoosh"`. |
| `meta.image` | The required path of the image, relative to the JSON file. |
| `meta.frameTags` | Frame tags, each with `name`, `from` and `to` (frame positions counted from 0), `direction` and `repeat`. Every tag becomes an animation with the durations of its frames. |
| `meta.slices` | Slices. A slice whose first key has a `center` becomes a nine-slice. Its `bounds` are relative to the frame at the position the `frame` of the key gives, 0 by default. Every other slice becomes [frame data](#frame-data): a box named after the slice on the frames its keys cover, or a point when the user data `data` of the slice is `"point"`. |

The tag directions `forward` and `reverse` loop, and `pingpong` and `pingpong_reverse` play back and forth. A `repeat` of `"1"` plays the tag once. An absent `repeat` or `"0"` loops forever. Both layouts keep their frames in file order, so a tag counts the positions of the file, even when frames named `hero 0` to `hero 11` would sort in another order by name.

A slice key holds from its frame until the frame of the next key, and the last key until the last frame. A key with an empty `bounds` hides the slice from its frame on. A box slice marks the `bounds` of each key as its box, and the `pivot` of a key, relative to its bounds, becomes the pivot of the frames it covers. A point slice marks the `pivot` of each key, or the middle of its bounds.

Loading an atlas can also raise these errors:

- `The frame tag "<name>" repeats more than once, which atlases do not support. Leave its repeat count empty to loop forever or set it to 1 to play once.`
- `The direction of a frame tag must be "forward", "reverse", "pingpong" or "pingpong_reverse", not "<name>".`
- `A frame tag refers to frames that do not exist.`
- `The atlas has the frame "<name>" twice.` and `The atlas has the animation "<name>" twice.`
- `The slice "<name>" has a key for a frame that does not exist.`
- `The slice "<name>" reaches past the pixels its frame keeps in the atlas. Keep the slice inside the opaque pixels of the frame or export the atlas without trimming.`
- `The center of the slice "<name>" must lie inside its bounds.`

### Skeleton files

A `.skeleton2d` file is JSON in pixels and degrees, with y growing downward. The [skeletons section of the guide](../2d/animation.md#skeletons) explains bones, slots, skins, clips, layers and constraints. Every key that is not listed raises an error that names it.

| Key | Meaning |
| --- | --- |
| `atlas` | The path of the [sprite atlas](#atlas-files) whose frames the attachments show, relative to the file. |
| `bones` | A list of bones, parents before their children. Each has `name`, `parent` (every bone but the first, the root), `x`, `y`, `rotation`, `scaleX`, `scaleY` and `length`, which inverse kinematics reads. |
| `slots` | A list of slots in draw order. Each has `name`, `bone`, `attachment` (the name it starts with), `color` and `blend`, one of the blend modes of [draws](graphics2d.md#draw-order) up to `opaque`, since the modes that mix with what lies below blend groups alone. |
| `skins` | Skins by name, each mapping slot names to attachments by name. The skin `default` always exists, and another skin falls back to it. An attachment has `type` (`'region'`, the default, `'mesh'`, `'point'` or `'boundingBox'`), `frame` (the frame of the atlas, the name of the attachment by default), `x`, `y`, `rotation`, `scaleX`, `scaleY`, `width`, `height` and `color`. A mesh has `uvs` from 0 to 1 over its frame, `triangles`, and `vertices` in the space of its bone or `weights`, a list for each vertex of `{bone, x, y, weight}`. |
| `ik` | Inverse kinematics constraints, each with `name`, `bones` (one bone, or a bone and its child), `target`, `bendPositive` and `mix`. |
| `transform` | Transform constraints, each with `name`, `bones`, `target`, `rotateMix`, `translateMix`, `rotation`, `x` and `y`. |
| `clips` | Clips by name. Each has `bones` (`rotate` keys with `value`, and `translate` and `scale` keys with `x` and `y`), `slots` (`attachment` keys with `name`, an empty name to hide, and `color` keys with `color`), `deform` (by slot and mesh, keys with `offsets` for each vertex or weight, which every skin with the mesh shares, so the mesh has the same vertices in all of them), `ik` (keys with `mix` and `bendPositive`), `tracks` (by the name of a [track of a plugin](../2d/animation.md#tracks-and-blend-nodes-of-plugins) and by target, keys with `value`, a number or a list of up to four numbers), `drawOrder` (keys with the `order` of every slot), `events` (each with `time`, `name` and `data`, any JSON value that the listeners receive) and an optional `duration`, which defaults to the time of its last key. |

Every key of a timeline has `time` and a `curve` toward the next key: `'linear'`, the default, `'step'`, the name of an [easing](tween.md#easing), or four numbers of a cubic Bezier curve. Events at the time 0 of a looping clip fire each time it wraps.

Errors name the file and the part at fault, such as these, where `<file>` is the path of the file, or `animation2d.newSkeleton` for a description table:

- `The file "<file>" lacks the key "atlas".` and `The file "<file>" has the unknown key "<key>". It takes "atlas", "bones", "slots", "skins", "ik", "transform" or "clips".`
- `The skeleton "<file>" needs at least one bone.` and `The bone "<name>" of "<file>" needs a parent, since only the first bone is the root.`
- `The bone "arm" of "<file>" names the unknown bone "torso".`, and the same for the slots, skins, weights, constraints and clips that name a bone or a slot, and `The clip "<clip>" of "<file>" names the unknown inverse kinematics constraint "<name>".`
- `The key "bones[1].name" of "<file>" needs a name that is not empty and that no other bone has, not "root".`, and the same for slots.
- `The slot "<name>" of "<file>" has the blend mode "<blend>", which mixes with what lies below and blends groups alone.`
- `The slot "<name>" of "<file>" starts with the attachment "<attachment>", which no skin has.`
- `The frame "cape" of the attachment "cape" of the slot "cape" of "<file>" does not exist in the atlas of the skeleton.`
- `The mesh attachment "cape" of the slot "cape" of "<file>" needs three vertices or more, one pair of texture coordinates for each and whole triangles.` and `A triangle of the attachment "cape" of the slot "cape" of "<file>" refers to a vertex that does not exist.`
- `The keys of the rotate of the bone "root" in the clip "walk" of "<file>" must follow each other in time.`
- `Every draw order key in the clip "walk" of "<file>" lists every slot once.` and `The draw order keys in the clip "walk" of "<file>" must follow each other in time.`
- `The clip "<clip>" of "<file>" names the track "<name>", whose name needs the id of its plugin and a dot, such as "effects.glow".`
- `The key "clips.walk.bones.root" of "<file>" has the unknown key "spin". It takes "rotate", "translate" or "scale".`, and the same for slots, which take `"attachment"` and `"color"`.
- `The key "<key>" of "<file>" needs a number, not <value>.`, and the same for the other kinds of value, such as `true or false`, `a text`, `a color such as "#RRGGBB" or "#AARRGGBB"` or `a whole number from 0 to 4294967295` for an item of `triangles`, whose path names its items, such as `bones[0].x`.
- `The key "<key>" of "<file>" needs "region", "mesh", "point" or "boundingBox", not <value>.` for a `type`, and the same for a `blend` with the blend modes.
- `The key "<key>" of "<file>" needs "linear", "step", the name of an easing or four numbers of a Bezier curve, not <value>.` for a `curve`.
- A mistake of the JSON syntax of a file names the file with the line and the column of the mistake.

```json
{
    "atlas": "puppet.json",
    "bones": [
        {"name": "root"},
        {"name": "hip", "parent": "root", "y": -74},
        {"name": "thigh", "parent": "hip", "rotation": 90, "length": 36}
    ],
    "slots": [{"name": "thigh", "bone": "thigh", "attachment": "thigh"}],
    "skins": {"default": {"thigh": {"thigh": {"x": 18, "rotation": 90}}}},
    "clips": {
        "walk": {
            "bones": {"thigh": {"rotate": [{"time": 0, "value": 25, "curve": "sineInOut"}, {"time": 0.4, "value": -25, "curve": "sineInOut"}, {"time": 0.8, "value": 25}]}},
            "events": [{"time": 0.4, "name": "step", "data": {"foot": "left"}}]
        }
    }
}
```

## SpriteAnimation2D

A `SpriteAnimation2D` is a value that holds a texture, a list of frames with their durations and a loop mode. It comes from `animation2d.fromGrid`, `animation2d.fromFrames`, `atlas:animation` and `atlas:animationFromFrames`. The method `animator:add` of a sprite animator stores a copy, so changing an animation afterwards does not change the animator.

### animation2d.fromGrid(texture, options)

Cuts a [`SpriteAnimation2D`](#spriteanimation2d) from a grid of cells of the same size in `texture`. Cells count from 1, left to right and top to bottom. The table `options` takes:

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `frameWidth` | number | required | The cell width in pixels. |
| `frameHeight` | number | required | The cell height in pixels. |
| `cells` | table | every cell | The cell numbers to play, in order. Cells can repeat. |
| `framesPerSecond` | number | `10` | Frames per second. |
| `loop` | string | `'loop'` | The [loop mode](animation.md#loop-modes). |
| `margin` | Vec2 | `{0, 0}` | Empty pixels around the whole grid, as `{x, y}`. |
| `spacing` | Vec2 | `{0, 0}` | Empty pixels between cells, as `{x, y}`. |
| `ticksPerFrame` | integer | `0` | Above 0, every frame lasts this many ticks and the animation advances with `animator:step`. |

These errors can come up: an argument error that says `framesPerSecond must be positive`, `A grid animation needs a texture, a positive frame size and a positive frame rate.`, `A grid animation needs frames that a spacing never overlaps.`, `The frame size does not fit the texture.`, `A grid animation has at most 65536 frames.` and `A grid animation refers to a cell outside the texture.` Any other key raises `Unknown option "<key>".`

```lua
local animation2d = require('haylen.animation2d')
local assets = require('haylen.assets')

local idle = animation2d.fromGrid(assets.texture('sprites/knight/idle.png'), {frameWidth = 192, frameHeight = 192, framesPerSecond = 10})
local slash = animation2d.fromGrid(assets.texture('sprites/knight/attack.png'), {frameWidth = 192, frameHeight = 192, cells = {1, 2, 3, 4}, framesPerSecond = 12, loop = 'once'})
print(idle.frameCount, slash.duration)
```

### animation2d.fromFrames(texture, frames, options)

Builds a [`SpriteAnimation2D`](#spriteanimation2d) from a list of frames in `texture`. A frame is a source rectangle, or a table with `source`, the rectangle, `offset` (`{x, y}`, default none) and `originalSize` (`{width, height}`, the size of `source` by default), the place of a trimmed frame inside its frame before trimming, and its [frame data](#frame-data): `pivot` (`{x, y}`), `duration` in seconds, `ticks`, `boxes` (a list of `{name, x, y, width, height}`), `points` (a list of `{name, x, y}`) and `events` (a list of names). The optional table `options` takes `framesPerSecond` (default `10`), which gives the frames without a `duration` theirs, and `loop` (default `'loop'`).

An empty list raises an argument error that says `expected at least one frame`. A key that a frame table does not know raises `Unknown option "<key>".` The `boxes` or `points` of a frame that are not a table raise `The option "<option>" of "<function>" is invalid: <reason>.`, and an item of them that is not a table raises `The item <n> of "<list>" of "<function>" is invalid: <reason>.`. A frame that lasts no time raises `A frame lasts a positive number of seconds.`, and a mix of frames with and without ticks raises `Every frame of an animation counts ticks, or none does.`

```lua
local animation2d = require('haylen.animation2d')
local assets = require('haylen.assets')

local fire = animation2d.fromFrames(assets.texture('effects/fire.png'), {
    {0, 0, 64, 64},
    {64, 0, 64, 64},
    {128, 0, 64, 64},
    {192, 0, 64, 64},
}, {framesPerSecond = 8, loop = 'pingPong'})

local punch = animation2d.fromFrames(assets.texture('fighters/brawler.png'), {
    {source = {0, 0, 240, 240}, pivot = {117, 237}, ticks = 2},
    {source = {240, 0, 240, 240}, pivot = {111, 237}, ticks = 3, events = {'swing'}, boxes = {{name = 'hit', x = 150, y = 60, width = 100, height = 40}}},
    {source = {480, 0, 240, 240}, pivot = {111, 237}, ticks = 4},
}, {loop = 'once'})
print(fire.frameCount, punch.countsTicks)
```

### Properties

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `duration` | number | read | The length of one pass in seconds, the sum of the frame durations, or in ticks for an animation that counts them. |
| `cycleDuration` | number | read | The length of one full cycle in seconds or ticks. It equals `duration`, except on ping-pong animations, whose cycle also covers the way back without repeating the end frames. |
| `countsTicks` | boolean | read | Whether the frames count ticks, so the animation advances with `animator:step`. |
| `frameCount` | integer | read | The number of frames. |
| `texture` | Texture | read | The texture the frames come from. |
| `loop` | string | read and write | The [loop mode](animation.md#loop-modes). |

```lua
local animation2d = require('haylen.animation2d')
local assets = require('haylen.assets')

local run = animation2d.fromGrid(assets.texture('sprites/knight/run.png'), {frameWidth = 192, frameHeight = 192, framesPerSecond = 10})
run.loop = 'pingPong'
print(run.duration, run.cycleDuration, run.countsTicks, run.frameCount, run.texture)
```

### anim:frame(index)

Returns the source `Rect2D` of the frame `index`, counted from 1. An index outside the animation raises an argument error that says `frame index out of range`.

### anim:frameAt(time)

Returns the frame number, counted from 1, that the animation shows `time` seconds, or ticks, after it starts, following its loop mode.

```lua
local animation2d = require('haylen.animation2d')
local assets = require('haylen.assets')

local run = animation2d.fromGrid(assets.texture('sprites/knight/run.png'), {frameWidth = 192, frameHeight = 192, framesPerSecond = 10, loop = 'once'})
local source = run:frame(2)
print(source.x, run:frameAt(0.25), run:frameAt(10))
```

### anim:frameData(index)

Returns the frame `index`, counted from 1, as a table with `source`, `offset`, `originalSize`, `duration`, `ticks`, `pivot` (a `Vec2`, absent without one), `boxes`, `points`, `events` and `outline` (a list of `Vec2`, absent without one), in the shape `fromFrames` takes them, besides the `outline`, which only an atlas builder traces. An index outside the animation raises an argument error that says `frame index out of range`.

### anim:addEvent(index, name)

Adds the event `name` to the frame `index`, counted from 1, which a sprite animator that plays the animation reports with its `event` event. A sprite animator keeps the copy it received, so add events before `animator:add`. An index outside the animation raises an argument error that says `frame index out of range`.

```lua
local animation2d = require('haylen.animation2d')
local assets = require('haylen.assets')

local walk = animation2d.fromGrid(assets.texture('sprites/knight/run.png'), {frameWidth = 192, frameHeight = 192, framesPerSecond = 10})
walk:addEvent(2, 'step')
walk:addEvent(6, 'step')
print(walk:frameData(2).events[1], walk:frameData(1).source.width)
```

## SpriteAnimator2D

A `SpriteAnimator2D` plays named sprite animations on one sprite. It shows the current frame on its sprite whenever the frame changes, after `play`, `seek`, `update` and `step`, so the app never copies frames by hand. It advances only when the app calls `animator:update` or `animator:step`. Create one with `animation2d.newSpriteAnimator`.

### animation2d.newSpriteAnimator(sprite)

Creates a [`SpriteAnimator2D`](#spriteanimator2d) that shows its frames on `sprite`, a `Sprite2D` of [`haylen.graphics2d`](graphics2d.md#sprite2d) or the [`sprite2d` component](nodes2d.md#components-of-2d-nodes) of a node. A frame sets the texture, source, width, height and pivot of the sprite. The pivot is the pivot of the frame, or `pivotX` and `pivotY` in the untrimmed frame, so trimmed atlas frames stay in place, and it mirrors where the sprite flips, so a flipped character stays on its feet. Position, scale, rotation, color and flips stay as the app sets them. Any other argument raises an argument error.

```lua
local animation2d = require('haylen.animation2d')
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local sheet = assets.texture('sprites/knight/run.png')
local warrior = graphics2d.newSprite(sheet, {x = 400, y = 300})
local animator = animation2d.newSpriteAnimator(warrior)
animator:add('run', animation2d.fromGrid(sheet, {frameWidth = 192, frameHeight = 192, framesPerSecond = 12}))
animator.pivotY = 0.75
animator:play('run')

scene.push({
    update = function(self, dt)
        animator:update(dt)
    end,
    render = function(self)
        graphics2d.beginScreen()
        warrior:draw()
    end,
})
```

### Properties

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `sprite` | Sprite, Component or nil | read | The sprite, or the `sprite2d` component, that shows the frames, or `nil` for an animator that a plugin made and shows itself. |
| `current` | string or nil | read | The name of the current animation, or `nil` before the first `play`. |
| `frame` | integer | read | The current frame number, counted from 1. |
| `time` | number | read and write | The time the current animation has played, scaled by `speed`, in seconds, or in ticks for an animation that counts ticks. Setting it [shows the frame there](#moving-the-time). |
| `paused` | boolean | read and write | Whether updates leave the time where it is, whatever animation plays, `false` by default. |
| `playing` | boolean | read | The value is `false` while the animator is paused, before the first `play` and after a one-shot animation finishes. |
| `finished` | boolean | read | The value is `true` when the current animation plays once and has reached its end. |
| `queuedCount` | integer | read | The number of animations waiting in the queue. |
| `speed` | number | read and write | The playback speed multiplier, `1` by default. |
| `pivotX`, `pivotY` | number | read and write | The pivot that the sprite takes for frames without a pivot, as a fraction of the untrimmed frame, `0.5` by default. |

### animator:add(name, anim)

Stores a copy of `anim` under `name`, and replaces an animation with the same name. An empty name or an animation without frames raises `An animation needs a name, a texture and at least one frame.`

### animator:has(name)

Returns `true` when an animation is stored under `name`.

### animator:animation(name)

Returns a copy of the `SpriteAnimation2D` stored under `name`. An unknown name raises `The animation "<name>" does not exist in this animator.`

```lua
local animation2d = require('haylen.animation2d')
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')

local sheet = assets.texture('sprites/knight/idle.png')
local animator = animation2d.newSpriteAnimator(graphics2d.newSprite(sheet))
animator:add('idle', animation2d.fromGrid(sheet, {frameWidth = 192, frameHeight = 192}))
print(animator:has('idle'), animator:has('fly'))
local idle = animator:animation('idle')
print(idle.frameCount, idle.duration)
```

### animator:play(name, restart)

Switches to the animation `name`, clears the queue and shows its frame. Playing the current animation again keeps its time unless `restart` is `true`. A paused animator shows the first frame of a new animation and stays paused, as its `paused` says. An unknown name raises `The animation "<name>" does not exist in this animator.`

```lua
local animation2d = require('haylen.animation2d')
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local input = require('haylen.input')
local scene = require('haylen.scene')

input.loadActions({actions = {{name = 'attack', type = 'button', bindings = {'key:space'}}, {name = 'freeze', type = 'button', bindings = {'key:f'}}}})

local knight = 'sprites/knight/'
local animator = animation2d.newSpriteAnimator(graphics2d.newSprite(assets.texture(knight .. 'idle.png')))
animator:add('idle', animation2d.fromGrid(assets.texture(knight .. 'idle.png'), {frameWidth = 192, frameHeight = 192}))
animator:add('attack', animation2d.fromGrid(assets.texture(knight .. 'attack.png'), {frameWidth = 192, frameHeight = 192, framesPerSecond = 12, loop = 'once'}))
animator:play('idle')

scene.push({
    update = function(self, dt)
        if input.pressed('attack') then
            animator:play('attack', true)
        end
        if input.pressed('freeze') then
            animator.paused = not animator.paused
        end
        animator:update(dt)
        print(animator.current, animator.frame, animator.time, animator.playing, animator.finished)
    end,
})
```

### Moving the time

Setting `animator.time` moves the current animation and shows the frame there. It reports none of the events `frame`, `event` and `complete`. Use it when a character switches to another animation and keeps its step, such as when it turns around. Before the first `play`, it does nothing. A `time` that is not a number raises an argument error, and an infinite or undefined time raises `The time of a sprite animator is a finite number.`

```lua
local animation2d = require('haylen.animation2d')
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')

local knight = 'sprites/knight/'
local animator = animation2d.newSpriteAnimator(graphics2d.newSprite(assets.texture(knight .. 'walk-left.png')))
animator:add('walkLeft', animation2d.fromGrid(assets.texture(knight .. 'walk-left.png'), {frameWidth = 192, frameHeight = 192}))
animator:add('walkRight', animation2d.fromGrid(assets.texture(knight .. 'walk-right.png'), {frameWidth = 192, frameHeight = 192}))
animator:play('walkLeft')
animator:update(0.3)

-- The knight turns around and keeps the step it was on.
local step = animator.time
animator:play('walkRight')
animator.time = step
print(animator.frame)
```

### animator:queue(name)

Adds `name` to the queue. The next queued animation starts from its first frame on the update that ends the current pass. A one-shot animation ends its pass when it finishes. A looping animation ends its pass at the end of the cycle it is in, measured with `cycleDuration`, so a looping animation that has already played for a while still finishes its current cycle first. With no current animation, or when the current one-shot animation has already finished, `queue` plays `name` at once from its first frame, which replays a one-shot animation that just finished when `name` is that animation. An unknown name raises `The animation "<name>" does not exist in this animator.`

### animator:clearQueue()

Removes every queued animation.

```lua
local animation2d = require('haylen.animation2d')
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')

local knight = 'sprites/knight/'
local animator = animation2d.newSpriteAnimator(graphics2d.newSprite(assets.texture(knight .. 'attack.png')))
animator:add('attack', animation2d.fromGrid(assets.texture(knight .. 'attack.png'), {frameWidth = 192, frameHeight = 192, loop = 'once'}))
animator:add('guard', animation2d.fromGrid(assets.texture(knight .. 'guard.png'), {frameWidth = 192, frameHeight = 192, loop = 'once'}))
animator:add('idle', animation2d.fromGrid(assets.texture(knight .. 'idle.png'), {frameWidth = 192, frameHeight = 192}))

animator:play('attack')
animator:queue('guard')
animator:queue('idle')
print(animator.queuedCount)
animator:clearQueue()
```

### animator:update(dt)

Advances the current animation by `dt` seconds times `speed` and shows the frame it reaches. It reports the events `frame` and `event` for every frame it enters, in order, even the frames a long update passes, and `complete`, and starts the next queued animation when the current pass ends. The events of the first frame run with the first update after an animation starts. A looping animation that a single update moves more than two cycles reports only the frames of its last two cycles. A listener that plays another animation stops the reports of the old one. Errors raised by the listeners propagate out of `update`. An animation that counts ticks raises `The animation "<name>" counts ticks, so it advances with "step".`, and an update or a `speed` that takes the time past every finite number raises `An animator advances only to a finite time, so its speed and its steps are finite numbers.`

### animator:step(ticks)

Advances an animation that counts ticks by `ticks` whole steps, 1 by default, times `speed`, with the same events as `update`, so a game on a fixed step plays its frames exactly. A negative count raises an argument error that says `ticks must not be negative`. An animation that counts seconds raises `The animation "<name>" counts seconds, so it cannot step by ticks.`

```lua
local animation2d = require('haylen.animation2d')
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local sheet = assets.texture('fighters/brawler.png')
local animator = animation2d.newSpriteAnimator(graphics2d.newSprite(sheet))
animator:add('jab', animation2d.fromGrid(sheet, {frameWidth = 240, frameHeight = 240, cells = {1, 2, 3}, ticksPerFrame = 2, loop = 'once'}))
animator:play('jab')

scene.push({
    fixedUpdate = function(self, step)
        animator:step(1)
    end,
})
```

### animator:box(name)

Returns the box `name` of the current frame as a `Rect2D` in the coordinates of the sprite of the animator. The box is placed, sized, scaled, turned and flipped as the sprite draws. A turned box returns the rectangle around its corners. A frame without such a box returns `nil`. An animator without a sprite gives the box around the origin.

### animator:point(name)

Returns the `x` and `y` of the point `name` of the current frame, placed through the sprite of the animator, or `nil` when the frame has no such point.

```lua
local animation2d = require('haylen.animation2d')
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local atlas = assets.load('units/archer.json', 'spriteAtlas2d')
local archer = graphics2d.newSprite(atlas.texture, {x = 300, y = 400})
local animator = animation2d.newSpriteAnimator(archer)
animator:add('shoot', atlas:animation('shoot'))
animator:play('shoot')

scene.push({
    update = function(self, dt)
        animator:update(dt)
    end,
    render = function(self)
        graphics2d.beginScreen()
        archer:draw()
        local x, y = animator:point('muzzle')
        if x then
            graphics2d.drawCircle(x, y, 4, '#FFFFE040')
        end
        local body = animator:box('body')
        if body then
            graphics2d.drawRectOutline(body, 2, '#FF40FF40')
        end
    end,
})
```

### animator:on(event, listener, options)

Calls `listener` with the [event table](animation.md#event-tables) of every report of `event` and returns a [`Connection`](signal.md#connection) that stops it. The listener ends with the `owner` of `options`, or with the default owner without one. Listeners run inside `animator:update` and `animator:step`, in the order they connected. The animator reports none of its events while nothing listens to them. A name the animator lacks raises `The sprite animator has no event "<name>". Its events are "frame", "event" and "complete".`

| Event | Table | Meaning |
| --- | --- | --- |
| `frame` | `{name, time, frame}` | The animation `name` entered the frame `frame`, counted from 1, in order. It is not reported for the first frame when an animation starts. |
| `event` | `{name, time, frame}` | The animation entered the frame `frame`, which holds the event `name`, for every event of every frame in order. That includes the first frame, on the first update after the animation starts. |
| `complete` | `{name, time}` | The one-shot animation `name` reached its end. A listener may call `play` to switch animations. |

```lua
local animation2d = require('haylen.animation2d')
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local log = require('haylen.log')

local knight = 'sprites/knight/'
local animator = animation2d.newSpriteAnimator(graphics2d.newSprite(assets.texture(knight .. 'idle.png')))
animator:add('idle', animation2d.fromGrid(assets.texture(knight .. 'idle.png'), {frameWidth = 192, frameHeight = 192}))
animator:add('attack', animation2d.fromGrid(assets.texture(knight .. 'attack.png'), {frameWidth = 192, frameHeight = 192, framesPerSecond = 12, loop = 'once'}))

animator:on('frame', function(event)
    if event.name == 'attack' and event.frame == 3 then
        log.info('The sword hits on frame 3.')
    end
end)
animator:on('event', function(event)
    log.info('The event ' .. event.name .. ' fired on frame ' .. event.frame .. '.')
end)
animator:on('complete', function(event)
    animator:play('idle')
end)
animator:play('attack')
```

A [state graph](animation.md#stategraph) plays its states on a sprite animator with `graph:newPlayer(animator)`.

## AnimatedBatch2D

An `AnimatedBatch2D` is a [sprite batch](graphics2d.md#spritebatch2d) whose sprites each play an animation of a shared set with their own time, speed and scale, advanced in C++. It comes from `animation2d.newAnimatedBatch`. Every update writes the source, the size and the pivot of the frame each sprite shows, mirrored where the sprite flips. Batches of 4096 sprites or more advance on the worker pool. Sprites are numbered from 1, and removing one renumbers the sprites after it. An index outside the batch raises an argument error that says `sprite index out of range`. A speed or a time that is no finite number raises `The speed and the time of a sprite of an animated batch are finite numbers.`

### animation2d.newAnimatedBatch(texture, animations)

Creates an [`AnimatedBatch2D`](#animatedbatch2d) of `texture` that plays the animations of the table `animations`, which maps names to `SpriteAnimation2D` values of that texture. The animations all count seconds or all count ticks. An animation of another texture or without frames raises `An animation of an animated batch needs a name, at least one frame and the texture of the batch.`, and a mix of seconds and ticks raises `The animations of an animated batch all count seconds or all count ticks.`

```lua
local animation2d = require('haylen.animation2d')
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local atlas = assets.load('units/villager.json', 'spriteAtlas2d')
local crowd = animation2d.newAnimatedBatch(atlas.texture, {walk = atlas:animation('walk'), idle = atlas:animation('idle')})
for index = 1, 2000 do
    crowd:add({x = math.random(0, 4000), y = math.random(0, 3000), animation = index % 3 == 0 and 'idle' or 'walk', speed = 0.8 + math.random() * 0.4})
end
local camera = graphics2d.newCamera()

scene.push({
    update = function(self, dt)
        crowd:update(dt)
    end,
    render = function(self)
        graphics2d.beginWorld(camera, {sort = 'y'})
        crowd:draw({layer = 1})
    end,
})
```

### Properties

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `finished` | table | read | A list of the numbers of the sprites whose one-shot animation ended in the last update. |
| `size` | integer | read | The number of sprites. |
| `texture` | Texture | read | The texture of the batch. |

### batch:add(sprite)

Adds a sprite and returns its number. The table takes the keys of a [sprite batch sprite](graphics2d.md#sprite-fields), whose `source`, `width`, `height`, `pivotX` and `pivotY` the animation sets. It also takes `animation`, the name of the animation the sprite plays from its start, the first by name without one, `speed` (default `1`), `scaleX` and `scaleY` (default `1`), which scale the frames, and `partColors`. An unknown animation raises `The animation "<name>" does not exist in this animated batch.`, and a batch without animations raises `The animated batch has no animation to play.`

### batch:set(index, fields)

Changes the keys of `add` that `fields` gives. A new `animation` plays from its start, unless the sprite already plays it.

### batch:get(index)

Returns the sprite as the table of `batch:get` of a sprite batch, with `animation`, `speed`, `scaleX`, `scaleY`, `frame`, counted from 1, and `time`.

### batch:play(index, name, restart)

Switches a sprite to the animation `name` from its start, unless it plays it already and `restart` is not `true`.

### batch:seek(index, time)

Moves a sprite to `time` of its animation and shows the frame there. The time is in seconds, or in ticks for animations that count ticks.

### batch:animation(index)

Returns the name of the animation of a sprite.

### batch:frame(index)

Returns the frame that a sprite shows, counted from 1.

### batch:remove(sprites)

Removes the sprite of an index, or those of a list of indices in one pass, and renumbers the sprites after each one, as [`batch:remove`](graphics2d.md#batchremovesprites) of a sprite batch does.

### batch:clear()

Removes every sprite.

### batch:reserve(count)

Makes room for `count` sprites ahead of adding them.

### batch:animationNames()

Returns the names of the animations of the batch.

### batch:addAnimation(name, animation)

Adds an animation to the batch under `name`, or replaces the animation of that name, and the sprites that play a replaced animation show the frame of their time among its new frames. An empty name or an animation without frames raises `An animation of an animated batch needs a name and at least one frame.`, and an animation that counts ticks in a batch whose animations count seconds, or the other way round, raises `The animations of an animated batch all count seconds or all count ticks.`.

```lua
local animation2d = require('haylen.animation2d')
local assets = require('haylen.assets')

local atlas = assets.load('units.json', 'spriteAtlas2d')
local crowd = animation2d.newAnimatedBatch(atlas.texture, {walk = atlas:animation('walk')})
crowd:addAnimation('cheer', atlas:animation('cheer'))
local fan = crowd:add({x = 40, y = 60, animation = 'cheer'})
```

### batch:writeFields(buffer, fields, first)

Moves the fields of many sprites from a float buffer into the batch in one call, as [`batch:writeFields`](graphics2d.md#batchwritefieldsbuffer-fields-first) of a sprite batch does. A `first` below 1 raises an argument error that says `sprites are numbered from one`.

### batch:readFields(buffer, fields, first)

Copies the fields of many sprites into a float buffer in one call, as `batch:readFields` of a sprite batch does. A `first` below 1 raises an argument error that says `sprites are numbered from one`.

### batch:update(dt)

Advances every sprite by `dt` seconds times its speed. A batch whose animations count ticks raises `The animations of the animated batch count ticks, so it advances with "step".`

### batch:step(ticks)

Advances every sprite by `ticks` whole steps, 1 by default, times its speed, for animations that count ticks. A negative count raises an argument error that says `ticks must not be negative`, and a batch whose animations count seconds raises `The animations of the animated batch count seconds, so it cannot step by ticks.`

### batch:on(event, listener, options)

Listens to `'complete'`, which calls the listener once per update with one table, whose `sprites` lists the numbers of the sprites whose one-shot animation ended in it, and returns a `Connection`. The optional table `options` takes `owner`, and without one the listener takes the default owner. Another event raises `The animated batch has no event "<event>". Its only event is "complete".`

### batch:draw(order)

Draws every sprite in one call, with the [draw order](graphics2d.md#draw-order) keys of the optional table `order`.

A [state graph](animation.md#stategraph) plays its states on one sprite of a batch with `graph:newPlayer(batch, {sprite = index})`. A batch without a valid `sprite` raises `A state graph player of an animated batch needs the number of one of its sprites in "sprite".`

```lua
local animation2d = require('haylen.animation2d')
local assets = require('haylen.assets')
local collections = require('haylen.collections')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local atlas = assets.load('units/soldier.json', 'spriteAtlas2d')
local army = animation2d.newAnimatedBatch(atlas.texture, {march = atlas:animation('march'), fall = atlas:animation('fall')})
army:reserve(500)
for index = 1, 500 do
    local soldier = army:add({x = (index % 25) * 40, y = (index // 25) * 40, animation = 'march'})
    -- Each soldier starts on a step of its own, so the army never marches in lockstep.
    army:seek(soldier, (index % 7) * 0.1)
end
print(army.size, army:animation(7), army:frame(7), #army:animationNames())
local places = collections.newFloatBuffer(500 * 2)
army:readFields(places, {'x', 'y'})
for index = 1, 500 do
    places[index * 2] = places[index * 2] + 100
end
army:writeFields(places, {'x', 'y'})
army:remove(500)

scene.push({
    enter = function(self)
        army:on('complete', function(event)
            for _, index in ipairs(event.sprites) do
                army:set(index, {color = '#80FFFFFF'})
            end
        end, {owner = self})
        army:play(7, 'fall')
    end,
    update = function(self, dt)
        army:update(dt)
        print(#army.finished, army:get(7).time)
    end,
    exit = function(self)
        army:clear()
    end,
    render = function(self)
        graphics2d.beginScreen()
        army:draw()
    end,
})
```

## Skeleton2D

A `Skeleton2D` is the shared, unchanging hierarchy of a `.skeleton2d` file: its bones, slots, skins, constraints and clips. It comes from `assets.load(path)` or `animation2d.newSkeleton`, and any number of poses, animators and clip players share it. Two values compare equal with `==` when they are the same skeleton.

### animation2d.newSkeleton(description, atlas)

Creates a [`Skeleton2D`](#skeleton2d) from a description table in the [`.skeleton2d` format](#skeleton-files), without its `atlas` key, and a `SpriteAtlas2D`. The function `assets.load(path)` loads `.skeleton2d` files with their atlas on a worker thread instead.

```lua
local animation2d = require('haylen.animation2d')
local assets = require('haylen.assets')

local atlas = assets.load('animation/puppet.json', 'spriteAtlas2d')
local skeleton = animation2d.newSkeleton({
    bones = {{name = 'root'}, {name = 'body', parent = 'root', y = -40}},
    slots = {{name = 'body', bone = 'body', attachment = 'body'}},
    skins = {default = {body = {body = {}}}},
}, atlas)
print(skeleton.bones[2])
```

### Properties

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `bones` | table | read | The names of the bones. |
| `slots` | table | read | The names of the slots. |
| `skins` | table | read | The names of the skins. |
| `clips` | table | read | The names of the clips. |
| `events` | table | read | The names of the events of the clips. |

### skeleton:duration(clip)

Returns the length of a clip in seconds. A clip the skeleton lacks raises `The skeleton has no clip "<name>".`

```lua
local assets = require('haylen.assets')

local skeleton = assets.load('animation/puppet.skeleton2d')
print(#skeleton.bones, #skeleton.slots, skeleton.skins[1], #skeleton.events, skeleton:duration(skeleton.clips[1]))
```

## Pose2D

A `Pose2D` is the state of one character of a [`Skeleton2D`](#skeleton2d): the local transform of every bone, the attachment and color of every slot, the skin, the targets and mixes of its inverse kinematics and its place in the world. It comes from `animation2d.newPose`, which a [`ClipPlayer2D`](#clipplayer2d) poses, or from the `pose` of an [`Animator2D`](#animator2d), which lies in the space of the node of the animator, so its place and the targets of its inverse kinematics are in the space of that node. Two values compare equal with `==` when they are the same pose.

### animation2d.newPose(skeleton, options)

Creates a [`Pose2D`](#pose2d) of `skeleton` in its rest pose with its world transforms computed. The optional table `options` takes `skin`, `x`, `y`, `rotation`, `scaleX`, `scaleY` and `color`, and any other key raises `Unknown option "<key>".`

```lua
local animation2d = require('haylen.animation2d')
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local skeleton = assets.load('characters/knight.skeleton2d')
local knight = animation2d.newPose(skeleton, {skin = 'blue', x = 0, y = 200})
local camera = graphics2d.newCamera()

scene.push({
    render = function(self)
        graphics2d.beginWorld(camera, {sort = 'y'})
        knight:draw({layer = 2})
    end,
})
```

### Properties

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `x`, `y`, `rotation`, `scaleX`, `scaleY` | number | read and write | The place of the root in the world. |
| `color` | Color | read and write | Multiplies the color of every slot. |
| `skin` | string | read and write | The skin whose attachments the slots show. A skin the skeleton lacks raises `The skeleton has no skin "<name>".` |
| `skeleton` | Skeleton2D | read | The skeleton of the pose. |

### pose:setAttachment(slot, name)

Shows the attachment `name` of the skin in a slot, or nothing with `nil`. The slot starts every pose with it, so it stays while an animator plays clips that key no attachment of the slot, until another call or a new `skin`, which gives every slot the attachment that the skeleton names for it. A slot the skeleton lacks raises `The skeleton has no slot "<slot>".`, and an attachment the skin lacks raises `The slot "<slot>" has no attachment "<name>" in the skin "<skin>".`

### pose:bone(name)

Returns a table with the `length` of a bone in the skeleton, along its x axis, its local `x`, `y`, `rotation`, `scaleX` and `scaleY` and its `worldX`, `worldY`, `worldRotation` and `worldScaleX` as of the last world transforms, to attach other things to the bone. A bone the skeleton lacks raises `The skeleton has no bone "<name>".`

### pose:setIkTarget(constraint, x, y)

Makes an inverse kinematics constraint reach a point in the world instead of its target bone. A constraint the skeleton lacks raises `The skeleton has no inverse kinematics constraint "<name>".`, as the next two methods do.

### pose:clearIkTarget(constraint)

Gives an inverse kinematics constraint back its target bone.

### pose:setIkMix(constraint, mix)

Sets the mix from 0 to 1 that an inverse kinematics constraint starts every pose with, which the clips change.

### pose:setRest()

Puts every bone, slot and constraint back in the rest pose of the skeleton, with the attachments of `pose:setAttachment` and the mixes of `pose:setIkMix`, without the world transforms.

### pose:computeWorldTransforms()

Solves the constraints and computes the world transform of every bone, such as after moving the pose or setting a bone by hand. Animators and clip players do it after they pose.

### pose:point(slot)

Returns the `x` and `y` in the world of the point attachment that a slot shows, or `nil`.

### pose:channel(track, target)

Returns the value of a target of a [track of a plugin](../2d/animation.md#tracks-and-blend-nodes-of-plugins) as a `Vec4`, as the clips that played on the pose mixed it, which is the rest of the target where no clip keys it. A target that no clip of the skeleton keys raises `No clip of the skeleton keys the target "<target>" of the track "<track>".`.

### pose:setChannelRest(track, target, value)

Sets the rest of a target of a [track of a plugin](../2d/animation.md#tracks-and-blend-nodes-of-plugins), a `Vec4` that is zero until then, which every pose starts with and the clips change, so a crossfade and a layer blend a target that a clip leaves unkeyed toward it and an additive clip adds its difference from it. The pose of an animator takes the rest that the track reports. A target that no clip of the skeleton keys raises the error of `pose:channel`.

```lua
pose:setChannelRest('effects.glow', 'aura', m.vec4(0, 0, 0, 1))
```

### pose:bounds()

Returns the `Rect2D` around every region and mesh of the pose, which culls poses outside the view.

### pose:draw(order)

Draws the slots in draw order, with the [draw order](graphics2d.md#draw-order) keys of the optional table `order`, through the skeleton renderer of the [graphics guide](../2d/graphics.md#skeletons).

```lua
local animation2d = require('haylen.animation2d')
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local puppet = animation2d.newPose(assets.load('animation/puppet.skeleton2d'), {x = 400, y = 500})
puppet:setAttachment('hat', 'crown')
puppet:setIkMix('aim', 0.8)
puppet.x = 420
puppet.rotation, puppet.scaleX, puppet.scaleY = 0.1, -1, 1
puppet:computeWorldTransforms()

scene.push({
    render = function(self)
        graphics2d.beginScreen()
        local hand = puppet:bone('frontFore')
        print(hand.worldX, hand.worldY)
        local area = puppet:bounds()
        if area.width > 0 then
            puppet:draw()
        end
        local x, y = puppet:point('hand')
        if x then
            graphics2d.drawCircle(x, y, 4, '#FFFFE040')
        end
    end,
})
```

## Animator2D

An `Animator2D` is the handle of the `animator2d` component of a 2D node, which keeps a [`Pose2D`](#pose2d) of its skeleton and plays one clip of the skeleton by name on it in the update phase of the node trees. Every update poses the pose from its rest pose, plays the clip over it, mixes its layers over the clip in order, solves the constraints and computes the world transforms. The `skeleton2d` component of [`haylen.nodes2d`](nodes2d.md#skeleton2d) draws the pose in the space of the node, and the [2D animation guide](../2d/animation.md#skeletons) explains how they work together. Two handles of one animator compare equal with `==`. Once its component is removed, `valid` is `false` and every other member raises `The node "<path>" holds no "animator2d" component.`. An animator joins [`haylen.snapshots`](snapshots.md) as a part with `snapshots.add(name, animator)`, which keeps its clip, its layers and their crossfades by step and poses the pose when it restores one. A restore into an animator with other layers raises `The animator of "<path>" holds other layers than the state it restores. Restore a state into an animator with the same layers, added in the same order.`, and a state that plays a clip its skeleton lacks raises `The animator of "<path>" has no clip "<name>" in its skeleton, which plays in the state it restores. Give the animator the skeleton that played the state first.`.

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `valid` | boolean | read | Whether its node still holds the animator. |
| `clip` | string or nil | read and write | The name of the clip that plays, or nil for none. Setting another one plays that clip from its start, the one that plays already goes on, so `time = 0` starts it over, and nil stops. An animator without a skeleton raises `The animator of "<path>" has no skeleton, so it has no clip "<name>" to play. Give it a skeleton first.`, and a name of no clip of the skeleton raises `The skeleton of the animator of "<path>" holds no clip named "<name>".`. |
| `playing` | boolean | read | Whether a clip plays, which needs the skeleton and the clip that `clip` names. |
| `time` | number | read and write | The time in the clip, as `ClipPlayer2D` has it, or the time the next clip starts at while none plays. A time outside the clip raises `The time <time> lies outside the clip "<name>", which lasts <seconds> seconds.`, and a time below zero while none plays raises `The time of an animator is a finite number of seconds from zero, while it was given <value>.`. |
| `speed` | number | read and write | How fast it plays, negative to play backward. Setting it ends a change that [`animator:fadeSpeed`](#animatorfadespeedspeed-seconds) started. |
| `paused` | boolean | read and write | Whether the time stands still, for the clip, the clips of the layers and their fades. |
| `holding` | boolean | read and write | Whether a clip of `'once'` holds its last pose once it ends, `true` by default, or lets go of the pose there, so the parts it moved go back to the rest pose under the layers. |
| `loop` | string | read and write | `'loop'`, `'once'` or `'pingPong'`. |
| `finished` | boolean | read | Whether a clip of `'once'` reached the end it plays toward. |
| `elapsed` | number | read | The seconds of the clip that played since it started, as `ClipPlayer2D` counts them, or 0 while no clip plays. |
| `skeleton` | Skeleton2D or nil | read and write | The skeleton whose clips it plays, which many animators share. A new skeleton gives the animator a new pose at its rest and starts its clip and layers again, and nil takes the pose away. A skeleton whose clip ends before the `time` that the animator was given raises the error of `time` and changes nothing. A skeleton whose clips key a track that no plugin added raises `No animation track is named "<name>". Add the plugin that provides it to the app.`. |
| `pose` | Pose2D or nil | read | The pose it plays on, as of the last update, or nil without a skeleton. Its skin, attachments, colors and targets of inverse kinematics are the app's to set. |
| `layers` | list of strings | read | The names of the [layers](#animatoraddlayername-options), from the lowest to the highest. |
| `modifiers` | list of strings | read | The names of the [skeleton modifiers](#animatoraddmodifiername-description-options), in the order they run. |
| `blend` | table or nil | read and write | `{node, layers}`, a [blend node of a plugin](../2d/animation.md#tracks-and-blend-nodes-of-plugins) by name and the names of the layers whose weights it sets in every update, in its order, or nil for none. A blend node that no plugin added raises `No blend node is named "<name>". Add the plugin that provides it to the app.`, a blend without layers raises `The blend of the animator of "<path>" needs at least one layer for the blend node "<name>".`, a layer the animator lacks raises `The blend of the animator of "<path>" names the layer "<layer>", which the animator lacks. Add the layer first.`, a layer named twice raises `The blend of the animator of "<path>" names the layer "<layer>" twice.`, and another key raises `Unknown option "<key>".`. |
| `blendParameter` | Vec2 | read and write | The parameter that the blend node reads, such as the speed of a character in `x`, or a direction in both. A parameter that is not finite raises `The blend parameter of the animator of "<path>" needs finite numbers.`. |

### animation2d.animator(component)

Returns the [`Animator2D`](#animator2d) handle of a `Component` of the type `animator2d` of [`haylen.nodes2d`](nodes2d.md), which `node:addComponent('animator2d', properties)` adds. Its properties are `clip` (default `''`, no clip), `time` (default `0`), `speed` (default `1`), `loop` (default `'loop'`), `paused` (default `false`) and `holding` (default `true`), and another property raises `The "animator2d" component has no property "<name>".`. A `clip` that the component names before its skeleton holds it waits until a skeleton that holds it joins the animator. A component of another type raises `An animator handle needs an "animator2d" component.`.

```lua
local animation2d = require('haylen.animation2d')
local assets = require('haylen.assets')
local nodes = require('haylen.nodes')
local nodes2d = require('haylen.nodes2d')

local nodesWorld = nodes.newWorld()
local tree = nodes2d.tree(nodesWorld)
local knight = tree:add({name = 'knight', components = {skeleton2d = {}}})
local animator = animation2d.animator(knight:addComponent('animator2d', {clip = 'walk', speed = 1.5}))
animator.skeleton = assets.load('characters/knight.skeleton2d')
animator.pose.skin = 'blue'
```

### animator:fadeSpeed(speed, seconds)

Moves the `speed` to `speed` evenly over `seconds` of updates, or at once without `seconds`, so a walk slows to a stop or turns to play backward without a jump. The clips that start while the speed changes take it on, and a paused animator or one that plays no clip holds it. A speed that is not finite raises `The speed of the animator of "<path>" is a finite number, while it was given <speed>.`, and seconds below zero raise `The speed of the animator of "<path>" changes over a finite number of seconds from zero, while it was given <seconds>.`.

```lua
-- The windmill runs down once the wind stops.
animator:fadeSpeed(0, 1.5)
```

### animator:addLayer(name, options)

Adds a layer over the clip of the animator and the layers it holds, which plays a clip of the skeleton of its own from its start and mixes it over the pose by its weight. A clip of a 2D skeleton moves only the bones and slots that its tracks name, so a layer leaves the rest to the layers under it, and a mask keeps a layer to the bones it names even when its clip keys more. The table `options` takes:

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `clip` | string | required | The name of a clip of the skeleton. |
| `mode` | string | `'override'` | `'override'` moves each part toward the clip by the weight, and `'additive'` adds the difference of the clip from the rest pose, as [`player:sampleAdditive`](#playersampleadditivepose-weight-mask) does, such as a breath over any pose. |
| `weight` | number | `1` | How much of the layer shows, from 0 to 1. A layer at weight 0 plays on without its events, so a clip that is blended to nothing starts no sound of a step, and still reports the end of a clip of `'once'`. |
| `mask` | table | every bone | The bones that the layer moves by their names, each with a weight from 0 to 1 that multiplies `weight`, such as `{upperArm = 1, forearm = 0.5}`. The slots on a bone and the inverse kinematics constraints whose chains start at it take its weight, while a bone that the mask leaves out, the draw order and the targets of the tracks of plugins keep what the layers under it wrote. |
| `loop` | string | `'loop'` | `'loop'`, `'once'` or `'pingPong'`. |
| `speed` | number | `1` | How fast the clip of the layer plays, negative to play it backward. |
| `sync` | boolean | `false` | Whether the clip of the layer keeps step with the clip of the animator, at the same share of one pass in every update, so a run layer over a walk keeps the feet of both in step whatever their lengths. |
| `holding` | boolean | `true` | Whether a clip of `'once'` holds its last pose once it ends, or leaves the parts it moved to the layers under it. |

A missing `clip` raises `A layer of an animator plays a clip, so its option "clip" names a clip of the skeleton of the animator.`, an empty name raises `A layer of the animator of "<path>" needs a name, which the animator finds it by.`, a name it holds already raises `The animator of "<path>" holds a layer named "<name>" already.`, a weight outside 0 to 1 raises `The weight of the layer "<name>" must be from 0 to 1, while it was given <weight>.`, a speed that is not finite raises `The speed of the layer "<name>" must be a finite number.`, a mask that is no table of numbers by names raises `The mask of a layer is a table of the weights of bones by their names, such as {Spine = 1, Neck = 0.5}.`, a mask that names a bone the skeleton lacks or gives a bone a weight outside 0 to 1 raises `The layer "<name>" of the animator of "<path>" has a mask that cannot apply.` followed by the error of [`animation2d.newBoneMask`](#animation2dnewbonemaskskeleton-weights), and a later `skeleton` without a bone of a mask raises the same, an animator without a skeleton raises `The animator of "<path>" has no skeleton, so it has no clip "<clip>" for the layer "<name>". Give it a skeleton first.`, and a clip the skeleton lacks raises `The skeleton of the animator of "<path>" holds no clip named "<clip>" for the layer "<name>".`. A later `skeleton` without the clip of a layer stops that layer until a skeleton that holds it joins the animator, and a clone of the node keeps the layers. The layers are no properties of the component, so a loaded animator gets them from the app again. A frame that plays the same layers allocates nothing.

```lua
animator:addLayer('wave', {clip = 'wave', weight = 0})
animator:fadeLayer('wave', 1, 0.3)
animator:addLayer('aim', {clip = 'aim', mask = {upperArm = 1, forearm = 1, head = 0.5}})
animator:addLayer('breath', {clip = 'breath', mode = 'additive', weight = 0.6})
```

### animator:removeLayer(name)

Removes the layer of the name, and does nothing without one. A layer that the `blend` names raises `The blend node "<name>" of the animator of "<path>" blends the layer "<layer>". Take the blend away before the layer.`.

### animator:layerWeight(name)

Returns the weight of the layer of the name as of the last update. A name of no layer raises `The animator of "<path>" holds no layer named "<name>".`.

### animator:fadeLayer(name, weight, seconds)

Moves the weight of the layer of the name to `weight` evenly over `seconds` of updates, or at once without `seconds`, so a layer comes in and goes out without a jump. The `blend` sets the weights of the layers it names in every update instead. A name of no layer raises the error of `animator:layerWeight`, a weight outside 0 to 1 raises `The weight of the layer "<name>" must be from 0 to 1, while it was given <weight>.`, and seconds below zero raise `The layer "<name>" fades over a finite number of seconds from zero, while it was given <seconds>.`.

### animator:addModifier(name, description, options)

Adds a [skeleton modifier](#skeletonmodifier2d) of the name after the modifiers that the animator holds and returns it. The modifier moves the bones of the pose once the clip and the layers wrote it and the constraints of the skeleton solved it, as the [skeleton modifiers](../2d/animation.md#skeleton-modifiers) of the guide explain, and the next modifier starts from what it left. The table `description` names the `kind` of the modifier, which a script adds with [`animation2d.addModifierKind`](#animation2daddmodifierkindname-factory-options) and a plugin through its engine part, with the keys of that kind in plain values. In place of the table, `description` takes a `SkeletonModifier2D` that left its animator, which keeps its target unless `options` names one. The optional table `options` takes:

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `weight` | number | `1` | How much of what the modifier writes shows over the pose before it, from 0 to 1. |
| `target` | Node2D, Vec2, table or nil | nil | Where the modifier reaches, looks or copies from, as the `target` of [`SkeletonModifier2D`](#skeletonmodifier2d) takes it. |

```lua
-- The example of `animation2d.addModifierKind` adds the kind "sway".
local tail = animator:addModifier('tail', {kind = 'sway', bones = {'tailRoot', 'tailTip'}}, {weight = 0.8})
print(tail.moving)
```

A kind that nothing added raises `The key "kind" of the table of "animator:addModifier" names no kind of skeleton modifier. The kinds are <kinds>.`, or `The app and its plugins added none.` in place of the kinds, an empty name raises `A skeleton modifier of the animator of "<path>" needs a name.`, a name it holds already raises `The animator of "<path>" holds a skeleton modifier named "<name>" already. Give the modifier another name.`, a modifier that an animator holds raises `The skeleton modifier "<name>" of the animator of "<path>" is in an animator already, whose skeleton it is bound to. Make a modifier of its own for each animator, or remove it from the other one first.`, a weight outside 0 to 1 raises `The weight of the skeleton modifier "<name>" must be from 0 to 1, while it was given <weight>.`, and an unknown option raises `Unknown option "<key>".`. The modifiers are no properties of the component, so a loaded animator or a clone of its node gets them from the app again.

### animator:removeModifier(name)

Removes the modifier of the name, and does nothing without one. Once the last modifier leaves, the pose is again what the clips wrote.

### animator:modifier(name)

Returns the [`SkeletonModifier2D`](#skeletonmodifier2d) of the name, or nil without one.

### animator:modifierWeight(name)

Returns the weight of the modifier of the name as of the last update. A name of no modifier raises `The animator of "<path>" holds no skeleton modifier named "<name>".`.

### animator:fadeModifier(name, weight, seconds)

Moves the weight of the modifier of the name to `weight` evenly over `seconds` of updates, or at once without `seconds`, so a cape comes to rest without a jump of the pose. A name of no modifier raises the error of `animator:modifierWeight`, a weight outside 0 to 1 raises `The weight of the skeleton modifier "<name>" must be from 0 to 1, while it was given <weight>.`, and seconds below zero raise `The skeleton modifier "<name>" fades over a finite number of seconds from zero, while it was given <seconds>.`.

```lua
animator:fadeModifier('tail', 0, 0.3)
```

### animator:on(event, listener, options)

Listens to `'event'`, which calls the listener with the [event table](animation.md#event-tables) `{name, time, data}` of every event that the clip and the layers pass, with the `data` of the event in the file, or to `'complete'`, which calls it with the table `{name, time}` of the clip once a clip of `'once'` reaches its end, and returns a [`Connection`](signal.md#connection). The listeners run once the update phase of the frame ends, after every animator moved. The optional table `options` takes `owner`, and without one the listener takes the default owner. Another event raises `The animator has no event "<event>". Its events are "event" and "complete".`.

```lua
local animation2d = require('haylen.animation2d')
local assets = require('haylen.assets')
local nodes2d = require('haylen.nodes2d')
local scene = require('haylen.scene')

local tree, puppet, animator

scene.push({
    enter = function(self)
        tree = nodes2d.tree(scene.world(self))
        puppet = tree:add({name = 'puppet', components = {skeleton2d = {}}})
        animator = animation2d.animator(puppet:addComponent('animator2d', {clip = 'walk'}))
        animator.skeleton = assets.load('animation/puppet.skeleton2d')
        animator:on('event', function(event) print(event.name, event.time, event.data and event.data.foot) end, {owner = self})
    end,
})
```

A [state graph](animation.md#stategraph) plays its states on the clip of an animator with `graph:newPlayer(animator)`, or on one of its layers with `graph:newPlayer(animator, {layer = name})`, where a name of no layer raises the error of `animator:layerWeight`. Its clips crossfade by the `fade` of each transition: the clip of the state before plays on without its events and gives way to the new clip over the fade. Players on several layers of one animator make layers of states, such as legs that walk on the clip while the arms aim on a layer.

## SkeletonModifier2D

A `SkeletonModifier2D` is a step of procedural animation that moves the bones of the pose of an animator after its clips wrote it, such as a cape that swings or a tail that follows, which [`animator:addModifier`](#animatoraddmodifiername-description-options) makes from a description and returns. The [2D animation guide](../2d/animation.md#skeleton-modifiers) explains the order, the weights and the space of the skeleton. Two handles of one modifier compare equal with `==`.

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `target` | Node2D, table or nil | read and write | Where the modifier reaches, looks or copies from. A node places the target at every update while it lives, and a Vec2 or a table `{x, y, rotation, scaleX, scaleY}` is a place in the world that the app moves. It reads as its node while the node lives, or else as that table, which is the origin without a target. Another value raises `The target of a skeleton modifier is a node, a position or a table {x, y, rotation, scaleX, scaleY} of a place in the world, or nil for none.`. |
| `moving` | boolean | read | Whether the modifier still moves the pose without a change of the clips or of its target, as a cape that swings on does, so an app that redraws on change draws its next frame. |

### animation2d.addModifierKind(name, factory, options)

Adds a kind of skeleton modifier of the name and returns its `Connection`. The function `factory` receives the description of `animator:addModifier` as a table and returns the table of the modifier, whose function `apply(pose)` moves a [`ModifierPose2D`](#modifierpose2d) in every update, and whose optional functions `reset()` and `moving()` forget what the modifier kept and tell whether it still moves. The functions are called without the table, so they reach what they keep as upvalues. A modifier finds its bones by name in `apply`. The kind ends with its connection, with the owner of the optional table `options`, `{owner = owner}`, or without one with the default owner, and its modifiers then move nothing.

```lua
local animation2d = require('haylen.animation2d')

animation2d.addModifierKind('sway', function(description)
    local time = 0
    return {
        apply = function(pose)
            time = time + pose.deltaSeconds
            for index, bone in ipairs(description.bones) do
                pose:rotateModel(bone, math.sin(time * 3 - index * 0.6) * 0.15)
            end
        end,
        reset = function() time = 0 end,
        moving = function() return true end,
    }
end)
```

A name of a kind that exists raises `The kind of skeleton modifier "<name>" exists already. Give the kind another name.`, a factory that returns no table raises `The function of the kind of skeleton modifier "<name>" returned no modifier. Return a table with the function "apply".`, a table without `apply` raises `The modifier that the kind of skeleton modifier "<name>" made needs the function "apply".`, and a `reset` or `moving` that is no function raises `The field "<field>" of the modifier that the kind of skeleton modifier "<name>" made needs a function or nil.`. An error of `apply` stops the app with its message and gives the pose back as the clips wrote it last.

### animation2d.modifierKinds()

Returns the names of the kinds of skeleton modifiers that scripts and plugins added, in the order of their names. The engine adds none of its own, since the inverse kinematics of 2D is a constraint of the skeleton.

### modifier:reset()

Forgets what the modifier kept from the updates before, so the next update starts from the pose as it is, as after a character jumps to another place. The animator does it by itself once its node was off, or scaled to nothing, and is back.

## ModifierPose2D

A `ModifierPose2D` is the pose that the `apply` function of a kind of a script moves. It lives only during the call that receives it, and a use after the call raises `The pose of a skeleton modifier moves only while its "apply" function runs. Use the pose that each call receives.`. A bone is named by its name or by its place counted from 1, and one that the skeleton lacks raises `The skeleton has no bone "<name>".` or `The skeleton has <count> bones, counted from 1, so it has no bone <place>.`. A place is a table `{x, y, rotation, scaleX, scaleY}` in pixels and radians, as the fields of a node are.

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `boneCount` | integer | read | The bones of the skeleton. |
| `deltaSeconds` | number | read | The seconds of this update. |
| `world` | Transform2D | read | The transform that takes the space of the skeleton into the world. |
| `target` | table | read | The place of the target of the modifier in the space of the skeleton. |

### pose:findBone(name)

Returns the place of the bone of the name counted from 1, or nil without one.

### pose:boneLength(bone)

Returns the length of the bone in the skeleton file, along the x axis of the bone.

### pose:transform(bone)

Returns the place of the bone under its parent, as the modifiers before left it.

### pose:setTransform(bone, place)

Sets the place of the bone under its parent. A field that the table leaves out stays as it is, and another key raises `Unknown option "<key>".`.

### pose:modelTransform(bone)

Returns the place of the bone in the space of the skeleton, which is the space of the node of the animator.

### pose:setModelTransform(bone, place)

Sets the place of the bone in the space of the skeleton, under its parent as it is. A field that the table leaves out stays as it is, so `{rotation = angle}` turns the bone alone. A bone under one that is scaled to zero keeps its place.

### pose:rotateModel(bone, radians)

Turns the bone around its own position by an angle in the space of the skeleton, so the bones under it follow.

```lua
local animation2d = require('haylen.animation2d')

animation2d.addModifierKind('look', function(description)
    return {
        apply = function(pose)
            local head = pose:findBone(description.bone)
            local place = pose:modelTransform(head)
            local wanted = math.atan(pose.target.y - place.y, pose.target.x - place.x)
            pose:setModelTransform(head, {rotation = wanted})
            place = pose:transform(head)
            pose:setTransform(head, {rotation = math.max(-0.6, math.min(0.6, place.rotation))})
            print(pose.boneCount, pose:boneLength(head), pose.world:translation())
        end,
    }
end)
```

## ClipPlayer2D

A `ClipPlayer2D` plays one clip of a skeleton with its own time, speed, pause and loop mode, and samples it into any pose with a weight, so an app mixes clips by hand or plays one clip on many poses. It comes from `animation2d.newClipPlayer`.

### animation2d.newClipPlayer(skeleton, clip, options)

Creates a [`ClipPlayer2D`](#clipplayer2d) of the clip `clip` of `skeleton`. The optional table `options` takes `loop`, a [loop mode](animation.md#loop-modes) (default `'loop'`), `speed` (default `1`), `paused` (default `false`) and `time`, the time it starts at, which is the start of the clip, or its end while the speed is negative, without one. A clip the skeleton lacks raises `The skeleton has no clip "<name>".`, and any other key raises `Unknown option "<key>".`

```lua
local animation2d = require('haylen.animation2d')
local assets = require('haylen.assets')
local scene = require('haylen.scene')

local skeleton = assets.load('animation/puppet.skeleton2d')
local puppet = animation2d.newPose(skeleton, {x = 400, y = 500})
local walk = animation2d.newClipPlayer(skeleton, 'walk')
local wave = animation2d.newClipPlayer(skeleton, 'wave', {loop = 'pingPong', speed = 0.5})

scene.push({
    update = function(self, dt)
        walk:update(dt)
        wave:update(dt)
        puppet:setRest()
        walk:sample(puppet)
        wave:sample(puppet, 0.5)
    end,
})
```

### Properties

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `clip` | string | read and write | The clip it plays. Setting another one plays that clip from its start, and the one that plays already goes on, so `time = 0` starts it over. A clip the skeleton lacks raises `The skeleton has no clip "<name>".` |
| `time` | number | read and write | The time of the clip in seconds. Setting it moves without the events it skips, and a time outside the clip raises `The time <time> lies outside the clip "<name>", which lasts <seconds> seconds.` |
| `speed` | number | read and write | The playback speed, negative to play backward. A speed that is not finite raises `The speed of a clip player is a finite number, while it was given <value>.` |
| `paused` | boolean | read and write | Whether updates leave the time where it is. |
| `loop` | string | read and write | The [loop mode](animation.md#loop-modes). |
| `finished` | boolean | read | Whether a clip that plays once reached its end. |
| `elapsed` | number | read | The seconds of the clip that played since it started or since its time was set, from that time on, which keep growing past the ends of the clip. |
| `share` | number | read | The share of one pass of the clip that its time reached, from 0 to 1, or 0 for a clip without length, which another player [follows](#playerfollowshare). |

### player:update(dt)

Advances the clip by `dt` seconds times `speed` and reports the events it passed and the end of a clip that plays once. A time step that is negative or not finite raises `A clip player updates by a finite time step of zero or more seconds, while it was given <value>.`, and an update from a listener of the player raises `A clip player cannot update from a listener of its own events.`

### player:follow(share)

Moves the player to a share of one pass of its clip, from 0 to 1, by the shorter way, around the ends of a clip that loops, and reports what it passed as `update` does, unless the player is paused. So two clips of different lengths keep step, such as a walk and a run whose feet land together. A share outside 0 to 1 raises `A clip player follows a share of a pass from 0 to 1, while it was given <share>.`, and a listener that moves the player it listens to raises `A clip player cannot follow another clip from a listener of its own events.`.

```lua
walk:update(dt)
run:follow(walk.share)
```

### player:sample(pose, weight, mask)

Poses `pose` at the time of the clip, mixed over its current state by the share `weight` from 0 to 1, 1 by default, and computes its world transforms. The optional [`BoneMask2D`](#bonemask2d) `mask` multiplies the share of each bone, so the clip moves only the bones it weighs. Attachments and the draw order change only from a share of one half on. A mask of another skeleton than the pose raises `The bone mask that samples the clip "<clip>" weighs the bones of another skeleton than the pose. Make the mask for the skeleton of the pose.`

### player:sampleAdditive(pose, weight, mask)

Adds the clip at its time over `pose` as its difference from the rest pose, by the share `weight` from 0 to 1, 1 by default, and the optional `mask`, and computes the world transforms of the pose, as an [additive layer](../2d/animation.md#skeletons) does. Each bone turns by the turn of the clip and moves by its move times the share, and its scale grows by the scale of the clip raised to the share, while the deforms add their offsets, and the mixes of inverse kinematics and the targets of the tracks of plugins add their difference from the rest. Colors, attachments and the draw order have no difference to add, so they keep what the pose held. It raises the error of `player:sample` for a mask of another skeleton.

```lua
puppet:setRest()
walk:sample(puppet)
breath:sampleAdditive(puppet, 0.6)
```

### player:on(event, listener, options)

Calls `listener` with the [event table](animation.md#event-tables) of every report of `event` and returns a [`Connection`](signal.md#connection) that stops it, with the events and tables of [`animator:on`](#animatoronevent-listener-options-1) of an `Animator2D`. Listeners run inside `player:update`. A name the player lacks raises `The clip player has no event "<name>". Its events are "event" and "complete".`

## BoneMask2D

A `BoneMask2D` holds a weight for each bone of one skeleton, which multiplies the share of a clip that a clip player samples into a pose. The slots on a bone and the inverse kinematics constraints whose chains start at it take the weight of the bone, while the draw order and the targets of the tracks of plugins belong to no bone, so a mask leaves them to what the pose held. It comes from `animation2d.newBoneMask`, once, and serves every frame without allocating.

### animation2d.newBoneMask(skeleton, weights)

Creates a [`BoneMask2D`](#bonemask2d) of `skeleton` from the table `weights` of the weights of bones by their names, each from 0 to 1, where every bone it leaves out takes none. A table that is no table of numbers by names raises `The mask of a layer is a table of the weights of bones by their names, such as {Spine = 1, Neck = 0.5}.`, a name of no bone of the skeleton raises `The skeleton has no bone "<bone>", which the bone mask names.`, and a weight outside 0 to 1 raises `The weight of the bone "<bone>" in the bone mask must be from 0 to 1, while it was given <weight>.`

```lua
local animation2d = require('haylen.animation2d')
local assets = require('haylen.assets')
local scene = require('haylen.scene')

local skeleton = assets.load('animation/puppet.skeleton2d')
local puppet = animation2d.newPose(skeleton, {x = 400, y = 500})
local walk = animation2d.newClipPlayer(skeleton, 'walk')
local aim = animation2d.newClipPlayer(skeleton, 'aim')
local arms = animation2d.newBoneMask(skeleton, {upperArm = 1, forearm = 1, head = 0.5})

scene.push({
    update = function(self, dt)
        walk:update(dt)
        aim:update(dt)
        puppet:setRest()
        walk:sample(puppet)
        aim:sample(puppet, 1, arms)
    end,
})
```

### Properties

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `skeleton` | Skeleton2D | read | The skeleton whose bones the mask weighs. |

### mask:weight(bone)

Returns the weight of the bone of the name, from 0 to 1. A name of no bone of the skeleton raises `The skeleton of the bone mask has no bone "<bone>".`

## AtlasBuilder2D

An `AtlasBuilder2D` collects frames and packs them into one texture, as the [guide](../2d/animation.md#atlases-at-run-time) explains. It comes from `animation2d.newAtlasBuilder`.

### animation2d.newAtlasBuilder()

Returns an empty [`AtlasBuilder2D`](#atlasbuilder2d).

```lua
local animation2d = require('haylen.animation2d')

local builder = animation2d.newAtlasBuilder()
print(builder.size)
```

### Properties

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `size` | integer | read | The frames added so far. |

### builder:add(name, image, area)

Adds an [`Image`](graphics.md#image), or an area of it, as the frame `name`. A name given twice raises `The atlas has the frame "<name>" twice.`, and an area outside the image raises `The area of the frame "<name>" of an atlas is not inside its image.`

### builder:addAtlas(prefix, atlas, image)

Adds every frame of a `SpriteAtlas2D` with its pivot, boxes, points and events, and every animation of it, each named with `prefix` in front. Frames that share one region of the texture keep where each of them sits in its untrimmed frame. The frames are cut from `image`, the pixels of the texture of the atlas, such as `assets.loadAsync('hero.png', 'image')` gives. An image of another size than the texture raises `The image of an atlas added to an atlas builder has the size of the texture of the atlas.`

### builder:build(options)

Packs the frames into a `SpriteAtlas2D` on the frame thread and returns it. The optional table `options` takes:

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `padding` | integer | `2` | Pixels between frames, with half of them around the edges. |
| `extrude` | integer | `1` | Pixels each frame repeats its edges outward, at most half the padding. |
| `maxSize` | integer | `4096` | The largest width and height, at most `graphics.maxTextureSize()`. |
| `trim` | boolean | `true` | Leaves out the transparent borders of every frame. |
| `outlineCorners` | integer | `0` | The most corners, from 3 to 8, of the outline that each frame traces from its alpha, or `0` for none. A sprite of a frame with an outline draws that polygon instead of its rectangle, which saves the fill of large frames with transparent corners. A frame whose outline would cover more than 85 percent of its rectangle keeps the rectangle, which batches with more sprites. |
| `filter`, `wrap`, `mipmaps` | | | The options of the texture, as `graphics.newTexture` takes them. |

No frames raise `An atlas needs at least one image.`. A padding below zero or over `maxSize`, or an extrusion over half the padding, raises `An atlas needs a padding from zero to its largest size, an extrusion of at most half the padding and a positive largest size.`, and frames that need more room raise `The images of the atlas need more room than a texture of <n> pixels.`, and a count of outline corners outside its range raises `The outlines of the frames of an atlas have from 3 to 8 corners, or 0 for none, while it was given <n>.`

### builder:buildAsync(options)

Packs the frames on the task pool and returns a promise of the `SpriteAtlas2D`, with the options and errors of `build`. Only the texture is made on the frame thread, and frames added while it packs stay out.

The options also take two keys of the call, which `builder:build` does not take:

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `owner` | table or userdata | the [default owner](events.md#owners) | Gives the call up when the owner ends first. The promise then rejects with the code `cancelled`, which never stops the app. |
| `cancel` | `Cancellation` | none | Gives the call up when [`haylen.newCancellation`](haylen.md#haylennewcancellation) cancels it first, as the owner does. |

```lua
local animation2d = require('haylen.animation2d')
local assets = require('haylen.assets')
local async = require('async')

async.spawn(function()
    local builder = animation2d.newAtlasBuilder()
    builder:add('gem', assets.loadAsync('items/gem.png', 'image'):await())
    builder:add('coin', assets.loadAsync('items/coins.png', 'image'):await(), {0, 0, 32, 32})
    local items = builder:build({padding = 2, trim = true})
    for _, name in ipairs({'knight', 'archer'}) do
        local atlas = assets.loadAsync('units/' .. name .. '.json', 'spriteAtlas2d', {filter = 'linear'}):await()
        builder:addAtlas(name .. '/', atlas, assets.loadAsync('units/' .. name .. '.png', 'image'):await())
    end
    local packed = builder:buildAsync({padding = 4, extrude = 2, filter = 'linear'}):await()
    print(builder.size, items:hasFrame('gem'), #packed:frameNames())
end)
```

## SpriteAtlas2D

A `SpriteAtlas2D` holds the named frames, animations and nine-slices of an atlas, from `assets.load(path, 'spriteAtlas2d')`, `builder:build` or `atlas:subset`. Two atlas values compare equal with `==` when they are the same atlas.

### Properties

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `texture` | Texture | read | The atlas image. |

### atlas:frameNames()

Returns the list of frame names in file order.

### atlas:animationNames()

Returns the names of the animations made from frame tags, sorted.

### atlas:sliceNames()

Returns the names of the nine-slices made from slices, sorted.

```lua
local assets = require('haylen.assets')
local log = require('haylen.log')

local atlas = assets.load('ui/hero.json', 'spriteAtlas2d')
log.info('Frames: ' .. table.concat(atlas:frameNames(), ', '))
log.info('Animations: ' .. table.concat(atlas:animationNames(), ', '))
log.info('Slices: ' .. table.concat(atlas:sliceNames(), ', '))
```

### atlas:hasFrame(name)

Returns `true` when the atlas has a frame named `name`.

### atlas:hasAnimation(name)

Returns `true` when the atlas has an animation made from the tag `name`.

### atlas:hasSlice(name)

Returns `true` when the atlas has a nine-slice made from the slice `name`.

```lua
local assets = require('haylen.assets')

local atlas = assets.load('ui/hero.json', 'spriteAtlas2d')
print(atlas:hasFrame('hero 0'), atlas:hasAnimation('walk'), atlas:hasSlice('panel'), atlas:hasSlice('missing'))
```

### atlas:frame(name)

Describes the frame `name` with a table of these fields. An unknown name raises `The frame "<name>" does not exist in this atlas.`

| Field | Type | Meaning |
| --- | --- | --- |
| `source` | Rect | The frame rectangle in the atlas image, the same as `atlas:source(name)`. |
| `offset` | Vec2 | Where the trimmed rectangle starts inside the original frame. It is zero for untrimmed frames. |
| `originalSize` | Vec2 | The size of the frame before trimming. |
| `duration` | number | The frame duration in seconds. |
| `ticks` | integer | `0`, since atlas frames count seconds. |
| `pivot` | Vec2 or nil | The pivot that a box slice gives the frame. |
| `boxes` | table | The boxes of the frame, each `{name, x, y, width, height}`. |
| `points` | table | The points of the frame, each `{name, x, y}`. |
| `events` | table | The events of the frame. |
| `outline` | list of Vec2 or nil | The corners of the outline that `builder:build` traced with `outlineCorners`, as shares of the source, in order around the polygon. It is absent for a frame without one. |

```lua
local assets = require('haylen.assets')

local atlas = assets.load('ui/hero.json', 'spriteAtlas2d')
local frame = atlas:frame('hero 0')
print(frame.source.width, frame.offset.x, frame.originalSize.x, frame.duration, #frame.boxes, #frame.events)
```

### atlas:animation(name)

Returns a copy of the `SpriteAnimation2D` made from the tag `name`. An unknown name raises `The animation "<name>" does not exist in this atlas.`

```lua
local animation2d = require('haylen.animation2d')
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')

local atlas = assets.load('ui/hero.json', 'spriteAtlas2d')
local animator = animation2d.newSpriteAnimator(graphics2d.newSprite(atlas.texture))
animator:add('walk', atlas:animation('walk'))
animator:play('walk')
```

### atlas:slice(name)

Returns the `NineSlice2D` made from the slice `name`, ready for `graphics2d.drawNineSlice`. An unknown name raises `The slice "<name>" does not exist in this atlas.`

```lua
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local atlas = assets.load('ui/hero.json', 'spriteAtlas2d')
local panel = atlas:slice('panel')

scene.push({
    ui = function(self)
        graphics2d.beginScreen()
        graphics2d.drawNineSlice(panel, {100, 100, 400, 240})
    end,
})
```

### atlas:source(name)

Returns the source `Rect2D` of the frame `name` in the atlas image. An unknown name raises `The frame "<name>" does not exist in this atlas.`

```lua
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')

local atlas = assets.load('ui/hero.json', 'spriteAtlas2d')
local icon = graphics2d.newSprite(atlas.texture, {source = atlas:source('hero 1'), x = 64, y = 64})
```

### atlas:apply(sprite, name)

Shows the frame `name` on `sprite` and sets its texture, source, width, height and pivot. The pivot is the pivot of the frame, or the center of the untrimmed frame for a frame without one, mirrored where the sprite flips, as a sprite animator sets it. An unknown name raises `The frame "<name>" does not exist in this atlas.`

```lua
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')

local atlas = assets.load('ui/hero.json', 'spriteAtlas2d')
local sprite = graphics2d.newSprite(atlas.texture, {x = 300, y = 200})
atlas:apply(sprite, 'hero 0')
```

### atlas:subset(prefix)

Returns a `SpriteAtlas2D` of the frames, animations and slices whose names start with `prefix`, named without it, over the same texture, such as one character of an atlas that an [`AtlasBuilder2D`](#atlasbuilder2d) packed with many.

```lua
local assets = require('haylen.assets')

local atlas = assets.load('units/army.json', 'spriteAtlas2d')
local knight = atlas:subset('knight/')
print(knight:hasAnimation('run'), knight.texture == atlas.texture)
```

### atlas:animationFromFrames(names, options)

Builds a `SpriteAnimation2D` that shows the named frames in order at a fixed rate. The optional table `options` takes `framesPerSecond` (default `10`) and `loop` (default `'loop'`). An empty list raises `An atlas animation needs frames and a positive frame rate.`, and an unknown frame raises `The frame "<name>" does not exist in this atlas.`

```lua
local assets = require('haylen.assets')

local atlas = assets.load('ui/hero.json', 'spriteAtlas2d')
local blink = atlas:animationFromFrames({'hero 1', 'hero 2', 'hero 1'}, {framesPerSecond = 6, loop = 'once'})
print(blink.duration)
```

## Chain2D

A `Chain2D` is a row of points joined by segments of fixed lengths, which procedural animation bends, as the [guide](../2d/animation.md#procedural-animation-with-chains) explains. It comes from [`animation2d.newChain`](#animation2dnewchainoptions). Points are numbered from 1 at the root to `chain.count` at the end, and segments from 1 to `chain.count - 1`, where a segment runs from its point to the next one.

### animation2d.newChain(options)

Returns a [`Chain2D`](#chain2d) that lies straight from its root along `angle`. The table `options` takes these keys, and any other key raises `Unknown option "<key>".`:

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `x`, `y` | number | `0` | The root, the first point. |
| `lengths` | list of numbers | | The length of each segment, from the root on. |
| `segments`, `length` | integer, number | | A number of segments of the same length, in place of `lengths`. |
| `angle` | number | `0` | The direction in radians that the chain lies along from the root when it is made. |
| `maxBend` | number | `math.pi` | The largest bend in radians between two segments in a row, from 0, which keeps the chain straight, to `math.pi`, which lets it fold. |

Both `lengths` and `segments`, or neither, raise `A chain takes the lengths of its segments either as "lengths" or as "segments" of the same "length".`. A count outside 1 to 4096 raises `A chain needs from 1 to 4096 segments in "segments".`, and a length that is not a number greater than zero raises `Every segment of a chain needs a finite length greater than zero.`

```lua
local animation2d = require('haylen.animation2d')

local leg = animation2d.newChain({x = 400, y = 200, lengths = {90, 90}})
local snake = animation2d.newChain({x = 200, y = 300, segments = 24, length = 14, angle = math.pi, maxBend = 0.5})
print(leg.size, leg.length, snake.size)
```

### Properties

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `x`, `y` | number | read and write | The root. Writing it moves the whole chain with it. |
| `size` | integer | read | The points of the chain, one more than its segments. |
| `length` | number | read | The sum of the lengths of its segments. |
| `maxBend` | number | read and write | The largest bend between two segments in a row, kept between 0 and `math.pi`. |

### chain:reach(x, y, options)

Bends the chain from its root toward the point and returns whether its end reached it within the tolerance. A point out of reach stretches the chain straight toward it. The optional table `options` is read in one pass, so a reach for every leg in every frame costs little:

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `pole` | vector | none | A point on the side the joints bend toward. Without it, the joints keep the side they bend to. |
| `iterations` | integer | `10` | The most passes of the solver, from 1 to 1000. Another count raises an argument error that says `a reach needs from 1 to 1000 iterations`. |
| `tolerance` | number | `0.01` | How near the end must come to the point. |

### chain:follow(x, y)

Moves the first point to the head and drags each point after it to the length of its segment from the one before, within `maxBend`.

### chain:straighten(angle)

Lays the chain straight from its root along the angle in radians.

### chain:point(index)

Returns the `x` and `y` of a point. An index outside the chain raises an argument error that says `points are numbered from one to the count of the chain`.

### chain:angle(segment)

Returns the angle in radians of a segment. A segment outside the chain raises an argument error that says `segments are numbered from one to the count of the chain minus one`.

### chain:setPoint(index, x, y)

Places one point without moving the others, such as a point of a body pushed out of a wall or onto the ground. The next `reach` or `follow` restores the lengths of the segments from there. An index outside the chain raises the argument error of `chain:point`.

### chain:writePoints(buffer, first)

Writes the `x` and `y` of every point in order into a [`FloatBuffer`](collections.md#float-buffers) from the value at `first` on, which defaults to 1, so many chains reach Lua in one call each. A `first` below 1 raises an argument error that says `the values of a buffer are numbered from one`, and a buffer too small raises `The buffer holds <n> values, and the <n> points of the chain need <n> from value <n> on.`

```lua
local animation2d = require('haylen.animation2d')
local collections = require('haylen.collections')
local graphics2d = require('haylen.graphics2d')
local input = require('haylen.input')
local scene = require('haylen.scene')

local leg = animation2d.newChain({x = 400, y = 200, lengths = {90, 90}})
local snake = animation2d.newChain({x = 200, y = 300, segments = 24, length = 14, angle = math.pi, maxBend = 0.5})
local points = collections.newFloatBuffer(snake.count * 2)
local pole = {400, 0}

scene.push({
    update = function(self, dt)
        local x, y = input.mousePosition()
        local reached = leg:reach(x, y, {pole = pole, iterations = 12, tolerance = 0.5})
        snake:follow(x, y)
        if y > 600 then
            snake:setPoint(snake.count, x, 600)
        end
        snake:writePoints(points)
        if not reached then
            leg:straighten(leg:angle(1))
        end
        snake.maxBend = 0.4
    end,
    render = function(self)
        graphics2d.beginScreen()
        for index = 1, snake.count - 1 do
            local x1, y1 = snake:point(index)
            local x2, y2 = snake:point(index + 1)
            graphics2d.drawLine(x1, y1, x2, y2, 18 - index * 0.5, '#FF35B37E')
        end
        local hipX, hipY = leg:point(1)
        local kneeX, kneeY = leg:point(2)
        local footX, footY = leg:point(3)
        graphics2d.drawLine(hipX, hipY, kneeX, kneeY, 10, '#FFE8A93A')
        graphics2d.drawLine(kneeX, kneeY, footX, footY, 8, '#FFE8A93A')
    end,
})
```

## Errors

| Message | Cause |
| --- | --- |
| `Every frame of an animation counts ticks, or none does.` | Raised by [Frame data](#frame-data), as its section explains. |
| `Unknown option "<key>".` | Raised by [Atlas files](#atlas-files), as its section explains. |
| `The frame "<name>" of the atlas must lie inside its image of <width> by <height> pixels, with an area.` | Raised by [Atlas files](#atlas-files), as its section explains. |
| `Rotated atlas frames are not supported. Disable rotation in the packer.` | Raised by [Atlas files](#atlas-files), as its section explains. |
| `The option "<option>" of "<function>" is invalid: <reason>.` | Raised by `animation2d.fromFrames`, as its section explains. |
| `The item <n> of "<list>" of "<function>" is invalid: <reason>.` | Raised by `animation2d.fromFrames`, as its section explains. |
| `A frame lasts a positive number of seconds.` | Raised by `animation2d.fromFrames`, as its section explains. |
| `An animation needs a name, a texture and at least one frame.` | Raised by `animator:add` of a sprite animator, as its section explains. |
| `The animation "<name>" does not exist in this animator.` | Raised by `animator:animation` of a sprite animator, as its section explains. |
| `The time of a sprite animator is a finite number.` | Raised by the `time` of a sprite animator, as its section explains. |
| `The animation "<name>" counts ticks, so it advances with "step".` | Raised by `animator:update` of a sprite animator, as its section explains. |
| `An animator advances only to a finite time, so its speed and its steps are finite numbers.` | Raised by `animator:update` of a sprite animator, as its section explains. |
| `The animation "<name>" counts seconds, so it cannot step by ticks.` | Raised by `animator:step` of a sprite animator, as its section explains. |
| `The sprite animator has no event "<name>". Its events are "frame", "event" and "complete".` | Raised by `animator:on` of a sprite animator, as its section explains. |
| `An animation of an animated batch needs a name, at least one frame and the texture of the batch.` | Raised by `animation2d.newAnimatedBatch`, as its section explains. |
| `The animations of an animated batch all count seconds or all count ticks.` | Raised by `animation2d.newAnimatedBatch`, as its section explains. |
| `The animation "<name>" does not exist in this animated batch.` | Raised by `batch:add`, as its section explains. |
| `The animated batch has no animation to play.` | Raised by `batch:add`, as its section explains. |
| `An animation of an animated batch needs a name and at least one frame.` | Raised by `batch:addAnimation`, as its section explains. |
| `The animations of the animated batch count ticks, so it advances with "step".` | Raised by `batch:update`, as its section explains. |
| `The animations of the animated batch count seconds, so it cannot step by ticks.` | Raised by `batch:step`, as its section explains. |
| `The animated batch has no event "<event>". Its only event is "complete".` | Raised by `batch:on`, as its section explains. |
| `A state graph player of an animated batch needs the number of one of its sprites in "sprite".` | Raised by `graph:newPlayer` of an animated batch, as its section explains. |
| `The skeleton has no clip "<name>".` | Raised by `skeleton:duration` and `animation2d.newClipPlayer`, as their sections explain. |
| `The skeleton has no skin "<name>".` | Raised by `animation2d.newPose` and the `skin` of a pose, as their sections explain. |
| `The skeleton has no slot "<slot>".` | Raised by `pose:setAttachment`, as its section explains. |
| `The slot "<slot>" has no attachment "<name>" in the skin "<skin>".` | Raised by `pose:setAttachment`, as its section explains. |
| `The skeleton has no bone "<name>".` | Raised by `pose:bone`, as its section explains. |
| `The skeleton has no inverse kinematics constraint "<name>".` | Raised by `pose:setIkTarget`, as its section explains. |
| `The time <time> lies outside the clip "<name>", which lasts <seconds> seconds.` | Raised by the `time` of an animator and of a clip player, as their sections explain. |
| `The node "<path>" holds no "animator2d" component.` | Raised by every member of an `Animator2D` whose component was removed, as its section explains. |
| `An animator handle needs an "animator2d" component.` | Raised by `animation2d.animator`, as its section explains. |
| `The "animator2d" component has no property "<name>".` | Raised by `animation2d.animator`, as its section explains. |
| `The animator of "<path>" has no skeleton, so it has no clip "<name>" to play. Give it a skeleton first.` | Raised by the `clip` of an animator, as its section explains. |
| `The skeleton of the animator of "<path>" holds no clip named "<name>".` | Raised by the `clip` of an animator, as its section explains. |
| `The time of an animator is a finite number of seconds from zero, while it was given <value>.` | Raised by the `time` of an animator, as its section explains. |
| `A layer of an animator plays a clip, so its option "clip" names a clip of the skeleton of the animator.` | Raised by `animator:addLayer`, as its section explains. |
| `A layer of the animator of "<path>" needs a name, which the animator finds it by.` | Raised by `animator:addLayer`, as its section explains. |
| `The animator of "<path>" holds a layer named "<name>" already.` | Raised by `animator:addLayer`, as its section explains. |
| `The speed of the animator of "<path>" is a finite number, while it was given <speed>.` | Raised by `animator:fadeSpeed`, as its section explains. |
| `The speed of the animator of "<path>" changes over a finite number of seconds from zero, while it was given <seconds>.` | Raised by `animator:fadeSpeed`, as its section explains. |
| `The weight of the layer "<name>" must be from 0 to 1, while it was given <weight>.` | Raised by `animator:addLayer` and `animator:fadeLayer`, as their sections explain. |
| `The speed of the layer "<name>" must be a finite number.` | Raised by `animator:addLayer`, as its section explains. |
| `The animator of "<path>" has no skeleton, so it has no clip "<clip>" for the layer "<name>". Give it a skeleton first.` | Raised by `animator:addLayer`, as its section explains. |
| `The skeleton of the animator of "<path>" holds no clip named "<clip>" for the layer "<name>".` | Raised by `animator:addLayer`, as its section explains. |
| `The animator of "<path>" holds no layer named "<name>".` | Raised by `animator:layerWeight`, `animator:fadeLayer` and a state graph player of a layer the animator lacks, as their sections explain. |
| `The layer "<name>" fades over a finite number of seconds from zero, while it was given <seconds>.` | Raised by `animator:fadeLayer`, as its section explains. |
| `The animator of "<path>" holds other layers than the state it restores. Restore a state into an animator with the same layers, added in the same order.` | Raised by `snapshots.restore` for an animator, as the section [Animator2D](#animator2d) explains. |
| `The animator of "<path>" has no clip "<name>" in its skeleton, which plays in the state it restores. Give the animator the skeleton that played the state first.` | Raised by `snapshots.restore` for an animator, as the section [Animator2D](#animator2d) explains. |
| `The animator has no event "<name>". Its events are "event" and "complete".` | Raised by `animator:on` of an animator, as its section explains. |
| `The speed of a clip player is a finite number, while it was given <value>.` | Raised by the `speed` of a clip player, as its section explains. |
| `A clip player updates by a finite time step of zero or more seconds, while it was given <value>.` | Raised by `player:update`, as its section explains. |
| `A clip player cannot update from a listener of its own events.` | Raised by `player:update`, as its section explains. |
| `The clip player has no event "<name>". Its events are "event" and "complete".` | Raised by `player:on`, as its section explains. |
| `The bone mask that samples the clip "<clip>" weighs the bones of another skeleton than the pose. Make the mask for the skeleton of the pose.` | Raised by `player:sample`, as its section explains. |
| `The mask of a layer is a table of the weights of bones by their names, such as {Spine = 1, Neck = 0.5}.` | Raised by `animator:addLayer` and `animation2d.newBoneMask`, as their sections explain. |
| `The layer "<name>" of the animator of "<path>" has a mask that cannot apply. <reason>` | Raised by `animator:addLayer` and the `skeleton` of an animator, as the section of `animator:addLayer` explains. |
| `The skeleton has no bone "<bone>", which the bone mask names.` | Raised by `animation2d.newBoneMask`, as its section explains. |
| `The weight of the bone "<bone>" in the bone mask must be from 0 to 1, while it was given <weight>.` | Raised by `animation2d.newBoneMask`, as its section explains. |
| `The skeleton of the bone mask has no bone "<bone>".` | Raised by `mask:weight`, as its section explains. |
| `The atlas has the frame "<name>" twice.` | Raised by `builder:add`, as its section explains. |
| `The area of the frame "<name>" of an atlas is not inside its image.` | Raised by `builder:add`, as its section explains. |
| `The image of an atlas added to an atlas builder has the size of the texture of the atlas.` | Raised by `builder:addAtlas`, as its section explains. |
| `An atlas needs at least one image.` | Raised by `builder:build`, as its section explains. |
| `An atlas needs a padding from zero to its largest size, an extrusion of at most half the padding and a positive largest size.` | Raised by `builder:build`, as its section explains. |
| `The images of the atlas need more room than a texture of <n> pixels.` | Raised by `builder:build`, as its section explains. |
| `The outlines of the frames of an atlas have from 3 to 8 corners, or 0 for none, while it was given <n>.` | Raised by `builder:build`, as its section explains. |
| `The frame "<name>" does not exist in this atlas.` | Raised by `atlas:frame`, as its section explains. |
| `The animation "<name>" does not exist in this atlas.` | Raised by `atlas:animation`, as its section explains. |
| `The slice "<name>" does not exist in this atlas.` | Raised by `atlas:slice`, as its section explains. |
| `An atlas animation needs frames and a positive frame rate.` | Raised by `atlas:animationFromFrames`, as its section explains. |
| `A chain takes the lengths of its segments either as "lengths" or as "segments" of the same "length".` | Raised by `animation2d.newChain`, as its section explains. |
| `A chain needs from 1 to 4096 segments in "segments".` | Raised by `animation2d.newChain`, as its section explains. |
| `Every segment of a chain needs a finite length greater than zero.` | Raised by `animation2d.newChain`, as its section explains. |
| `The buffer holds <n> values, and the <n> points of the chain need <n> from value <n> on.` | Raised by `chain:writePoints`, as its section explains. |
| `No clip of the skeleton keys the target "<target>" of the track "<track>".` | Raised by `pose:channel` and `pose:setChannelRest`, as their sections explain. |
| `No animation track is named "<name>". Add the plugin that provides it to the app.` | Raised by the `skeleton` of an animator, as its section explains. |
| `No blend node is named "<name>". Add the plugin that provides it to the app.` | Raised by the `blend` of an animator, as its section explains. |
| `The blend of the animator of "<path>" needs at least one layer for the blend node "<name>".` | Raised by the `blend` of an animator, as its section explains. |
| `The blend of the animator of "<path>" names the layer "<layer>", which the animator lacks. Add the layer first.` | Raised by the `blend` of an animator, as its section explains. |
| `The blend of the animator of "<path>" names the layer "<layer>" twice.` | Raised by the `blend` of an animator, as its section explains. |
| `The blend parameter of the animator of "<path>" needs finite numbers.` | Raised by the `blendParameter` of an animator, as its section explains. |
| `The blend node "<name>" of the animator of "<path>" blends the layer "<layer>". Take the blend away before the layer.` | Raised by `animator:removeLayer`, as its section explains. |
