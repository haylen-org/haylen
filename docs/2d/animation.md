# 🎞️ Animation

This guide explains how to animate 2D images with the module `haylen.animation2d`. It is for developers who animate characters, effects and animated UI. It covers frame animations from sprite sheets and atlases and the data that frames carry for action games. It also covers the players that run animations, the state graphs of [`haylen.animation`](../core/animation.md) that pick an animation from the state of a character, skeletons with their poses, the animators of 2D nodes and clip players for characters made of parts, chains for procedural motion and atlases packed while the app runs. The [`haylen.animation2d` reference](../lua-api/animation2d.md) lists every function, option and error.

## Choosing a player

An animation is only data: a list of frames. A player runs it over time and shows the current frame. Pick the player that fits:

| Need | Use |
| --- | --- |
| One character whose code picks its animations. | A `SpriteAnimator2D`, which plays named animations on its sprite, queues the next one and reports frames, events and the end of a one-shot animation. |
| Many sprites of one texture, such as a crowd, bullets or coins. | An `AnimatedBatch2D`, which advances and draws every sprite in C++ with one call from Lua per frame. |
| A character whose animation follows its state, such as idle, run, jump and fall. | A `StateGraph` of [`haylen.animation`](../core/animation.md) with a `StateGraphPlayer` for each character. It drives a sprite animator, a sprite of a batch, or an animator of a node or one of its layers, so only the changes of state reach Lua. |
| A character made of parts, with smooth motion, aiming and equipment. | A `Skeleton2D` of a `.skeleton2d` file and a node for each character with the `animator2d` component, which plays clips on a pose with layers that mix them, crossfades, limbs that reach a target, skins and events, and the `skeleton2d` component, which draws the pose. |
| One clip of a skeleton played by hand, such as a scrubber or a mix that the app computes. | A `ClipPlayer2D`, which plays one clip with its own time and speed and samples it into any pose with a weight. |
| Legs, arms, bodies, tails and tentacles moved by code alone, such as procedural creatures. | A `Chain2D`, which reaches a target from its root or follows its head. |

## Frame animations

A `SpriteAnimation2D` is a list of frames of one texture. Each frame is a rectangle of the texture and lasts some time. The animation also has a [loop mode](../lua-api/animation.md#loop-modes), `'loop'`, `'once'` or `'pingPong'`, the same names that the clips of skeletons and of 3D take.

A sprite sheet is one image that holds the frames of an animation in a grid of cells of the same size. The function `animation2d.fromGrid` cuts an animation from it. Cells count from 1, left to right and top to bottom, and the option `cells` picks and orders them. The function `animation2d.fromFrames` builds an animation from a list of rectangles instead, for frames of different sizes.

```lua
local animation2d = require('haylen.animation2d')
local assets = require('haylen.assets')

local sheet = assets.texture('sprites/knight/attack.png')
local idle = animation2d.fromGrid(assets.texture('sprites/knight/idle.png'), {frameWidth = 192, frameHeight = 192, framesPerSecond = 10})
local slash = animation2d.fromGrid(sheet, {frameWidth = 192, frameHeight = 192, cells = {1, 2, 3, 4}, framesPerSecond = 12, loop = 'once'})
local flame = animation2d.fromFrames(assets.texture('effects/fire.png'), {{0, 0, 64, 64}, {64, 0, 64, 64}, {128, 0, 64, 64}}, {loop = 'pingPong'})
print(idle.frameCount, slash.duration, flame.cycleDuration)
```

## Sprite atlases

A sprite atlas is one image that packs many frames of different sizes, with a JSON file that names each frame. Art tools export atlases, and an atlas keeps the art of a whole character, or a whole game, in one texture. Load one with the `spriteAtlas2d` asset type of [`haylen.assets`](../lua-api/assets.md), which returns a `SpriteAtlas2D`.

The JSON of an atlas carries more than the frames:

- Frame tags become named animations, with the duration of each frame. Read one with `atlas:animation(name)`.
- Slices with a center become [nine-slices](graphics.md#nine-slices) for panels and buttons, images whose corners keep their size while the middle stretches. Read one with `atlas:slice(name)`.
- Other slices become frame data, the boxes and points described below.

Packers often trim the transparent border of each frame to save room. The atlas remembers where each trimmed frame sat in its original frame, so pivots stay still while the animation plays and the character does not shake.

The method `atlas:apply(sprite, name)` shows one named frame on a sprite, such as an icon. The [reference](../lua-api/animation2d.md#atlas-files) lists the fields of the JSON file.

```lua
local animation2d = require('haylen.animation2d')
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')

local atlas = assets.load('units/hero.json', 'spriteAtlas2d', {filter = 'linear'})
local hero = graphics2d.newSprite(atlas.texture, {x = 200, y = 300})
local animator = animation2d.newSpriteAnimator(hero)
for _, name in ipairs(atlas:animationNames()) do
    animator:add(name, atlas:animation(name))
end
local icon = graphics2d.newSprite(atlas.texture, {x = 64, y = 64})
atlas:apply(icon, 'hero 0')
local panel = atlas:slice('panel')
```

## Frame data

Action games read data at given frames, such as the frame where a sword can hit. Each frame of an animation can carry:

- A pivot, the point the frame stands on, such as the feet of a character.
- Boxes, named rectangles such as a hitbox that deals damage and a hurtbox that takes it.
- Points, named spots such as a hand that holds a weapon or the muzzle of a gun.
- Events, names that fire when the animation enters the frame, such as `'step'` for a footstep sound or `'swing'` for the start of a hit.
- Ticks, the length of the frame in fixed steps, as the next sections explain.

An atlas reads frame data from its slices. The function `animation2d.fromFrames` takes it as tables, and `anim:addEvent` adds events in code. The methods `animator:box` and `animator:point` of a sprite animator place a box or a point in the world. They go through the sprite of the animator, so they follow its position, scale, rotation and flips.

```lua
local animation2d = require('haylen.animation2d')
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local atlas = assets.load('fighters/brawler.json', 'spriteAtlas2d')
local fighter = graphics2d.newSprite(atlas.texture, {x = 400, y = 500, flipHorizontal = true})
local animator = animation2d.newSpriteAnimator(fighter)
animator:add('punch', atlas:animation('punch'))
animator:on('event', function(event)
    if event.name == 'swing' then
        local hitbox = animator:box('hit')
        print(event.frame, hitbox and hitbox.width)
    end
end)
animator:play('punch')

scene.push({
    update = function(self, dt)
        animator:update(dt)
    end,
})
```

## Sprite animators

A `SpriteAnimator2D` holds named animations and plays one at a time on the sprite that `animation2d.newSpriteAnimator(sprite)` binds it to, a sprite or the `sprite2d` component of a node. Each frame, call `animator:update(dt)`, which advances it and shows the frame it reaches on the sprite. The animator changes only the texture, source rectangle, size and pivot of the sprite. Its position, scale, rotation, color and flips stay yours.

The pivot of a frame keeps a character standing on the same spot. Frames without a pivot use `animator.pivotX` and `animator.pivotY`, a fraction of the untrimmed frame. When the sprite flips, the pivot flips with it, so a character that turns around stays on its feet.

- `animator:play(name)` switches to an animation. Playing the current one again keeps its time, unless you ask for a restart.
- `animator:queue(name)` plays an animation after the current one ends its pass, such as an idle after an attack.
- `animator.paused = true` holds the time where it stands until it is `false` again, whatever plays.
- `animator.speed` plays faster or slower.

The events `frame`, `event` and `complete` of `animator:on` report each new frame, each event of a frame and the end of a one-shot animation, each as one [event table](../lua-api/animation.md#event-tables) with the frame counted from 1. Their listeners run inside `animator:update`, in order, even for the frames that a long update skips over.

The name `attack` in this example is an [action](../input/input.md#the-action-map), which the app binds to its keys and buttons.

```lua
local animation2d = require('haylen.animation2d')
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local input = require('haylen.input')
local scene = require('haylen.scene')

local knight = 'sprites/knight/'
local hero = graphics2d.newSprite(assets.texture(knight .. 'idle.png'), {x = 400, y = 400})
local animator = animation2d.newSpriteAnimator(hero)
animator:add('idle', animation2d.fromGrid(assets.texture(knight .. 'idle.png'), {frameWidth = 192, frameHeight = 192}))
animator:add('attack', animation2d.fromGrid(assets.texture(knight .. 'attack.png'), {frameWidth = 192, frameHeight = 192, framesPerSecond = 12, loop = 'once'}))
animator:on('complete', function(event)
    animator:play('idle')
end)
animator:play('idle')

scene.push({
    update = function(self, dt)
        if input.pressed('attack') then
            animator:play('attack', true)
        end
        animator:update(dt)
    end,
    render = function(self)
        graphics2d.beginScreen()
        hero:draw()
    end,
})
```

## Fixed steps and ticks

Fighting and platform games run their logic in fixed steps, so a hit lands on the same frame on every machine. For them, an animation can count ticks instead of seconds: each frame lasts a whole number of fixed steps. Give `ticksPerFrame` to `animation2d.fromGrid`, or `ticks` to each frame of `animation2d.fromFrames`.

Advance such an animation with `animator:step(ticks)` inside the [`fixedUpdate`](../core/lifecycle.md#fixed-steps) of the scene, which runs once for each fixed step, never with `animator:update(dt)`. Every frame of an animation counts ticks, or none does.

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

## Animated batches

A sprite animator costs a call from Lua in every frame, which adds up for a crowd of hundreds. An `AnimatedBatch2D` is a [sprite batch](../lua-api/graphics2d.md#spritebatch2d) whose sprites each play an animation from a shared set, with their own time, speed and scale. The batch advances every sprite in C++, so a crowd of thousands costs one call to update and one call to draw. Batches of 4096 sprites or more advance on the worker pool. In C++, the batch is `graphics2d::AnimatedBatch2D`, which draws the sprites, and its `animation2d::BatchAnimator2D` plays their animations, as the [graphics guide](graphics.md#animated-batches) shows.

Sprites in a batch are numbered from 1. Removing a sprite renumbers the sprites after it. Listen to the `'complete'` event to learn which sprites finished a one-shot animation, once per update.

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

## State graphs

A [state graph](../core/animation.md#state-graphs) of `haylen.animation` picks the animation of a character from parameters that the game sets, such as its speed and the direction it faces. A player of the graph plays its states on a sprite animator, on one sprite of an animated batch with the option `sprite`, or on an `Animator2D` and on one of its layers with the option `layer`, where its transitions crossfade, so one clip fades into the next over the seconds of their `fade`. A blend space of four or eight points gives a character of 2D one clip for each direction it faces, in screen coordinates where `{0, 1}` points down. In this example, the atlas names its animations after the clips of the graph, such as `idleDown` and `slash`.

```lua
local animation = require('haylen.animation')
local animation2d = require('haylen.animation2d')
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local input = require('haylen.input')
local scene = require('haylen.scene')

local graph = animation.newStateGraph({
    parameters = {speed = 0, attack = 'trigger', facing = {0, 1}},
    states = {
        idle = {by = 'facing', points = {{clip = 'idleDown', at = {0, 1}}, {clip = 'idleUp', at = {0, -1}}, {clip = 'idleLeft', at = {-1, 0}}, {clip = 'idleRight', at = {1, 0}}}},
        run = {by = 'facing', points = {{clip = 'runDown', at = {0, 1}}, {clip = 'runUp', at = {0, -1}}, {clip = 'runLeft', at = {-1, 0}}, {clip = 'runRight', at = {1, 0}}}},
        slash = {clip = 'slash'},
    },
    transitions = {
        {from = 'idle', to = 'run', when = 'speed > 0.1'},
        {from = 'run', to = 'idle', when = 'speed <= 0.1'},
        {from = 'any', to = 'slash', when = 'attack'},
        {from = 'slash', to = 'idle', exitShare = 1},
    },
})
local atlas = assets.load('units/hero.json', 'spriteAtlas2d')
local animator = animation2d.newSpriteAnimator(graphics2d.newSprite(atlas.texture, {x = 300, y = 300}))
for _, name in ipairs(atlas:animationNames()) do
    animator:add(name, atlas:animation(name))
end
local player = graph:newPlayer(animator)

scene.push({
    update = function(self, dt)
        local x, y = input.vector('move')
        player:set('speed', math.sqrt(x * x + y * y))
        player:set('facing', {x, y})
        if input.pressed('attack') then
            player:trigger('attack')
        end
        player:update(dt)
        animator:update(dt)
    end,
})
```

## Skeletons

A skeleton animates a character made of parts, such as cut-out pieces or bendable meshes, on a hierarchy of bones. One small set of images then gives smooth motion, many animations, equipment swaps and aiming. A `.skeleton2d` file describes the character in JSON, as the [reference](../lua-api/animation2d.md#skeleton-files) describes.

The parts of a skeleton work like this:

- Bones form a tree, like the nodes of a [node tree](nodes.md): each bone sits on its parent. The `x`, `y`, `rotation`, `scaleX` and `scaleY` of a pose place the root bone in the world.
- A slot sits on a bone and shows one attachment at a time. An attachment is a region of the atlas, a mesh whose vertices follow one bone or several bones by weight, a point such as a hand, or an outline. Slots draw in order, and animations can change that order.
- A skin is a set of attachments, such as the blue armor or the red armor. The skin `default` always exists, and another skin falls back to it for the slots it leaves out.
- Clips turn, move and scale bones from their rest pose. They also color slots, swap attachments, bend meshes, change constraints, reorder slots and fire events.

Four parts split the work, as in 3D:

- A `Skeleton2D` is the shared hierarchy of a file: the bones, slots, skins, constraints and clips. It never changes once loaded, so many characters share one file.
- A `Pose2D` is the state of one character: the transform of each bone, the attachment and color of each slot, the skin, the targets of inverse kinematics and the place of its root. It draws itself with `pose:draw`.
- An animator is the `animator2d` [component](nodes.md#other-components) of a 2D node, and `animation2d.animator(component)` returns its `Animator2D` handle. It keeps a pose of its `skeleton` and plays the clip that its `clip` names on that pose in every frame. Layers mix more clips over that one, as the section [Layers of an animator](#layers-of-an-animator) explains.
- The `skeleton2d` component of the same node draws the pose of the animator of its node. The pose lies in the space of the node, so the node moves, turns, scales and tints the character, and the tree draws it in its order with the other drawables of its nodes.

Setting the clip that an animator plays already changes nothing, so a clip plays again once its `time` goes back to `0`. An attack of `'once'` therefore starts with both, and a second press strikes again from the first frame, with the events of the clip and `'complete'`:

```lua
local animation2d = require('haylen.animation2d')
local assets = require('haylen.assets')
local input = require('haylen.input')
local nodes2d = require('haylen.nodes2d')
local scene = require('haylen.scene')

scene.push({
    enter = function(self)
        local tree = nodes2d.tree(scene.world(self))
        local hero = tree:add({name = 'Hero', x = 400, y = 600, components = {skeleton2d = {}}})
        self.animator = animation2d.animator(hero:addComponent('animator2d', {clip = 'idle'}))
        self.animator.skeleton = assets.load('units/hero.skeleton2d')
        self.animator:on('complete', function()
            self.animator.clip, self.animator.loop = 'idle', 'loop'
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

The method `animator:fadeSpeed(speed, seconds)` moves the speed evenly over the seconds, so a windmill runs down, a walk slows to a stop and a clip turns to play backward without a jump. The clips that start while it changes take it on:

```lua
animator.clip = 'walk'
animator:fadeSpeed(0, 0.4)
```

### Layers of an animator

A layer plays one more clip of the skeleton over the clip of the animator, with its own time, loop and weight: `animator:addLayer(name, {clip, weight, loop, speed})`. Later layers mix over earlier ones, so a walk as the clip and a wave as a layer mix into a walking wave. A clip of a 2D skeleton moves only the bones and slots that its tracks name, so a layer of an aim moves the arm and leaves the legs to the walk.

- **Mask.** A mask keeps a layer to some bones even when its clip keys the whole body. So `{clip = 'shoot', mask = {upperArm = 1, forearm = 1, head = 0.5}}` plays the arms and half the head of a full-body clip over the walk, with the slots on those bones and the inverse kinematics constraints whose chains start at them.
- **Fades.** The method `animator:fadeLayer(name, weight, seconds)` moves the weight of a layer over some seconds, so a layer comes in and goes out smoothly.
- **Events.** A layer reports the events of its clip while its weight is above 0, so a walk that is blended to nothing under a run starts no sound of its steps. The end of a clip of `'once'` counts at any weight.
- **Sync.** A layer with `sync = true` plays its clip at the share of one pass of the clip of the animator, so a run layer over a walk keeps the strides together.
- **Holding.** A clip of `'once'`, of the animator or of a layer, holds its last pose once it ends. With `holding = false` it hands the parts it moved back to the rest pose and the layers under it.
- **Additive.** A layer with `mode = 'additive'` adds its clip over the layers under it instead of moving the parts toward it. A 2D clip keys its turns, moves and scales as differences from the rest pose, so a breath or a flinch adds its motion to whatever the walk does, by the weight and the mask of the layer.

### Poses, constraints and events

A `ClipPlayer2D` plays one clip without layers and samples it into any pose with a weight, for an app that mixes clips itself, scrubs through one or poses a character without nodes. A `BoneMask2D` of `animation2d.newBoneMask(skeleton, weights)` keeps such a sample to the bones it weighs, made once and used in every frame.

The animators move in the update phase of the nodes plugin, before the scenes update, so the `update` of a scene reads the pose of this frame, and an app that redraws on change keeps drawing while one of them plays. The component keeps the name of its clip and the way it plays as its properties `clip`, `time`, `speed`, `loop`, `paused` and `holding`, so `node:saveComponents()` saves them. The skeleton, the layers and the skeleton modifiers are objects of the app, so a loaded animator gets them from the app again.

Constraints bend bones toward goals:

- Inverse kinematics bends one bone, or a bone and its child, so the end of the chain reaches a target. The target is a bone, or a point in the space of the pose that the app gives with `pose:setIkTarget`, such as the mouse for an arm that aims.
- Transform constraints make bones follow the rotation and the place of another bone.

Events fire as the clips pass them, and reach the listeners of `animator:on('event')` as one [event table](../lua-api/animation.md#event-tables) with the `data` that the file gives them, once every animator of the frame moved. A [state graph](#state-graphs) plays its states on the clip of an animator, or on one of its layers with the option `layer`, and crossfades by the `fade` of each transition along its `curve`, in step with `sync`, as [crossfades and sync](../core/animation.md#crossfades-and-sync) explain: the clip of the state before plays on without its events and gives way to the new clip. With players on the clip and on layers, one animator plays layers of states, such as legs that walk while the arms aim. The [blend trees](../core/animation.md#blend-trees) of states play on the clip of an animator, over its clip and under its layers: each part of each bone takes the clips that move it by their weights, so a bone that a mask leaves out takes the clips beside it, while the draw order and the tracks of plugins follow the clips without a mask. The clips of an `add` node add to the pose by their weights after them, as an additive layer does. A layer keeps one clip, so a player on a layer plays no tree.

A draw sends the slots in draw order as meshes of the atlas texture, through the skeleton renderer of the [graphics guide](graphics.md#skeletons). Neighboring slots of one blend mode share a draw call, and lit canvases light them like other meshes. Posing and skinning run in C++ on the frame thread, and nothing allocates once the buffers of a pose, an animator and the renderer have grown.

A game that rolls back its simulation, such as a fighting game over the network, adds the animator to the [snapshots](../lua-api/snapshots.md) with `snapshots.add('fighter', animator)`. The snapshots then keep, for every step, the clip of the animator and of each layer and the clips that each one fades out of by name, with their times, the fades and the weights, and a restore plays those clips again and poses the pose at once, without the events between, so the steps after it pass the same events as the first time. C++ joins an animator through `core::StatePart<animation2d::Animator2D>`.

```lua
local animation2d = require('haylen.animation2d')
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local input = require('haylen.input')
local m = require('haylen.math')
local nodes2d = require('haylen.nodes2d')
local scene = require('haylen.scene')

local camera = graphics2d.newCamera()
local tree, knight, animator

scene.push({
    enter = function(self)
        tree = nodes2d.tree(scene.world(self))
        knight = tree:add({name = 'knight', y = 200, components = {animator2d = {clip = 'walk'}, skeleton2d = {layer = 2}}})
        animator = animation2d.animator(knight:component('animator2d'))
        animator.skeleton = assets.load('characters/knight.skeleton2d')
        animator.pose.skin = 'blue'
        animator:addLayer('slash', {clip = 'slash', weight = 0})
        animator:on('event', function(event)
            if event.name == 'step' then
                print('Footstep of the ' .. event.data.foot .. ' foot.')
            end
        end, {owner = self})
    end,
    update = function(self, dt)
        animator:fadeLayer('slash', input.down('attack') and 1 or 0, 0.1)
        local aim = knight:toLocal(m.vec2(camera:screenToWorld(input.mousePosition())))
        animator.pose:setIkTarget('aim', aim.x, aim.y)
    end,
    render = function(self)
        graphics2d.beginWorld(camera, {sort = 'y'})
        tree:draw()
    end,
})
```

## Skeleton modifiers

Some motion has no clip, because it depends on what happens in the game: a cape that swings behind every step, a tail that follows a jump, a head that watches an enemy. A skeleton modifier is a step of code that moves the bones after the clips. In every update, an animator does this in order:

1. The clip and the layers write the pose.
2. The constraints of the skeleton bend their bones, such as an arm that reaches.
3. The modifiers run in the order the app added them, each over the pose that the one before it left.

So a cape sees the arm where it ends up, and the pose that a modifier leaves is the one that draws. Every update starts again from what the clips wrote, or from what they wrote last while none plays, so a modifier never piles its motion up by accident. While an animator holds modifiers, only the clips, the constraints and the modifiers write the bones of its pose, so code that moves a bone by hand does it in a modifier. A modifier that fails stops the app with its error and gives the pose back as the clips wrote it last. What a modifier has to remember, such as the speed of a cape, it keeps itself.

A script adds a kind of modifier with `animation2d.addModifierKind(name, factory, {owner})`. The factory gets the description of each modifier and returns a table with the function `apply(pose)`. The animator then takes a modifier of that kind by its name:

```lua
local animation2d = require('haylen.animation2d')

animation2d.addModifierKind('look', function(description)
    return {
        apply = function(pose)
            local head = pose:modelTransform(description.bone)
            pose:setModelTransform(description.bone, {rotation = math.atan(pose.target.y - head.y, pose.target.x - head.x)})
        end,
    }
end)
animator:addModifier('look', {kind = 'look', bone = 'head'}, {target = enemy, weight = 0.7})
animator:fadeModifier('look', 0, 0.3)
```

- **The space of the skeleton.** `pose:modelTransform` and `pose:setModelTransform` work in the space of the node of the animator, so a modifier works the same for a character that turned around or grew. The property `pose.world` takes a point of that space into the world, for a modifier that keeps joints in the world, as a cape does. Lengths are in pixels, angles in radians, and y grows downward.
- **The target.** A target is a node, which the modifier follows while the node lives, or a place in the world. The property `pose.target` is that place in the space of the skeleton.
- **The weight.** The weight mixes what a modifier writes with the pose before it, and `animator:fadeModifier` moves it over some seconds without a jump.
- **Redraw on change.** An app that redraws on change draws the next frame while a clip plays. A modifier that goes on by itself, such as a cape that still swings, says so with its function `moving`.
- **Rolling back.** The snapshots of an animator keep the weight of each modifier and the values that a modifier of C++ or of a plugin saves.

The engine has no kinds of its own in 2D, since a skeleton file already holds the inverse kinematics of its limbs, and `pose:setIkTarget` moves the target of one. A kind of a script costs one Lua call for each modifier in every update. An animator without modifiers pays nothing.

C++ that compiles with the engine derives a class from `animation2d::SkeletonModifier2D`, whose `apply` moves a `ModifierPose2D`, and gives it to `Animator2D::addModifier`, or adds a kind to the registry `Animation2DPlugin::getSkeletonModifiers()`, which makes modifiers from descriptions.

### Animators from plugins

Plugins of every language that calls C work on the characters of an app through four services of the [plugin contract](../tools/contract.md).

The registry `haylen.animation2d.SkeletonModifiers2D` adds a kind of skeleton modifier, such as a cape or the poses of a motion capture. The name of the kind starts with the id of the plugin and a dot, and a script names it in `animator:addModifier` like any other kind. The plugin implements the interface `SkeletonModifier2D`, of which it always writes `create` and `apply`. This kind also finds its bone in `bind` and frees its values in `destroy`. A kind that keeps values between updates writes `reset` and the pair `save` and `restore` too, and answers `isMoving` with `true` while it moves on by itself:

- `create` makes a modifier from the description and answers its number, which every other function takes.
- `bind` finds the bones of the modifier in the skeleton.
- `apply` moves them in every update through a `ModifierPose2D`, which is valid during the call alone.
- `isMoving` tells whether the modifier goes on by itself, and `save` and `restore` let it roll back with its animator.

The service `haylen.animation2d.Animators2D` reaches the animator of a node by the keys of its tree and its node, as `haylen.nodes.Trees` names them. It gives the animator its skeleton, adds, fades and removes layers and modifiers, sets the blend and its parameter, makes the player of a [state graph](../core/animation.md#state-graphs-from-plugins) for the clip of the animator or for one of its layers, hands over the bones and reads the whole pose in one call. The clip, the time and the speed are properties of the component `animator2d`, which `haylen.nodes.Trees` sets, and `listenComponent` of that service hears its [events](../core/plugins.md#events-of-components).

This kind turns a bone toward the target by a share of the way in every update, and the plugin adds it to a character of the app:

<!-- example
struct AimSettings {
    std::string bone;
    float share = 0.0F;
    int index = 0;

    static AimSettings read(const haylen::core::Variant& description);
};
class Aim;
extern Aim aim;
extern HaylenObject modifiersObject;
extern HaylenObject animatorsObject;
extern HaylenOwner owner;
struct StudioPlugin {
    void start(haylen::core::Engine& engine);
    void watch(std::uint64_t tree, std::uint64_t guard, std::uint64_t hero);
};
-->
```cpp
#include <unordered_map>

#include "haylen/2d/animation/Animators2DClient.hpp"
#include "haylen/2d/animation/SkeletonModifier2DProvider.hpp"
#include "haylen/2d/animation/SkeletonModifiers2DClient.hpp"
#include "haylen/core/Engine.hpp"

class Aim final : public haylen::animation2d::SkeletonModifier2DProvider {
  public:
    std::uint64_t create(const haylen::animation2d::SkeletonModifier2DClient::Options& options) override {
        aims.emplace(++last, AimSettings::read(options.description));
        return last;
    }

    void bind(std::uint64_t modifier, haylen::animation2d::Skeleton2DClient skeleton) override {
        AimSettings& aim = aims.at(modifier);
        aim.index = skeleton.findBone(aim.bone);
    }

    void apply(std::uint64_t modifier, haylen::animation2d::ModifierPose2DClient pose) override {
        const AimSettings& aim = aims.at(modifier);
        const haylen::animation2d::Skeleton2DClient::Transform bone = pose.getModelTransform(aim.index);
        const haylen::math::Vec2 way = pose.getTarget().position - bone.position;
        pose.rotateModel(aim.index, haylen::math::Math::wrapAngle(way.getAngle() - bone.rotation) * aim.share);
    }

    void destroy(std::uint64_t modifier) noexcept override {
        aims.erase(modifier);
    }

  private:
    std::unordered_map<std::uint64_t, AimSettings> aims;
    std::uint64_t last = 0;
};

void StudioPlugin::start(haylen::core::Engine&) {
    const haylen::animation2d::SkeletonModifiers2DClient modifiers(modifiersObject);
    modifiers.add("studio.aim", aim.getClient(), owner);
}

void StudioPlugin::watch(std::uint64_t tree, std::uint64_t guard, std::uint64_t hero) {
    const haylen::animation2d::Animators2DClient animators(animatorsObject);
    const haylen::core::Variant description = haylen::core::Variant::fromMap({
        {"bone", haylen::core::Variant::fromString("head")},
        {"kind", haylen::core::Variant::fromString("studio.aim")},
        {"share", haylen::core::Variant::fromNumber(0.2)},
    });
    animators.addModifier(tree, guard, "watch", description, {.weight = 1.0F, .targetNode = hero});
}
```

A failure of a function reaches the app with the words of the plugin, and the character keeps the pose of its clips. Once the kind is removed or its owner ends, its modifiers move nothing, and the plugin lets go of those that are left.

The services `haylen.animation2d.Skeletons2D` and `haylen.animation2d.SpriteAtlases2D` make skeletons and atlases while the app runs, such as the character of an editor. An atlas takes a texture, its frames and its animations, and a skeleton takes the JSON of a [`.skeleton2d`](../lua-api/animation2d.md) file over an atlas:

```cpp
void StudioPlugin::dress(std::uint64_t tree, std::uint64_t node, HaylenHandle sheet) {
    using Atlases = haylen::animation2d::SpriteAtlases2DClient;
    const Atlases atlases(atlasesObject);
    const HaylenAnimation2DSpriteAtlases2DFrame body = Atlases::Frame::toC({.name = "body", .source = {0.0F, 0.0F, 32.0F, 64.0F}});
    const HaylenHandle atlas = atlases.create(owner, {.texture = sheet, .frames = {&body, 1}});

    const haylen::animation2d::Skeletons2DClient skeletons(skeletonsObject);
    const HaylenHandle skeleton = skeletons.create(owner, {.document = character, .atlas = atlas});
    haylen::animation2d::Animators2DClient(animatorsObject).setSkeleton(tree, node, skeleton);

    // The animator keeps the skeleton and the skeleton its atlas, so the plugin lets go of both.
    skeletons.release(skeleton);
    atlases.release(atlas);
}
```

A plugin also takes the skeleton of a file. It loads the asset with `haylen.assets.Assets`, passes its `getValue` to `Skeletons2D.fromInstance` and gives the handle to the animator. The function `getInstance` goes the other way: it hands the skeleton to scripts as the `Skeleton2D` that they know, and an asset type of the plugin [loads its files as skeletons](../content/loading.md#objects-of-the-engine-from-a-plugin) with it.

### Sprite animators from plugins

The service `haylen.animation2d.SpriteAnimators2D` plays the frames of an atlas, as [`animation2d.newSpriteAnimator`](../lua-api/animation2d.md#spriteanimator2d) does for scripts. An animator takes every animation of an atlas or some of several atlases by name. It plays, queues, seeks and stops them, moves by seconds or by ticks, tells its frame and calls listeners on its frames, events and ends. The function `show` puts the frame on the `sprite2d` component of a node:

<!-- example
struct Torch {
    HaylenHandle animator = 0;
    std::uint64_t tree = 0;
    std::uint64_t node = 0;
};
extern Torch torch;
extern HaylenObject spriteAnimatorsObject;
extern HaylenOwner owner;
struct StudioPlugin {
    void addTorch(std::uint64_t tree, std::uint64_t node, HaylenHandle atlas);
    void update(float deltaSeconds);
};
-->
```cpp
#include "haylen/2d/animation/SpriteAnimators2DClient.hpp"

void StudioPlugin::addTorch(std::uint64_t tree, std::uint64_t node, HaylenHandle atlas) {
    const haylen::animation2d::SpriteAnimators2DClient animators(spriteAnimatorsObject);
    torch = {.animator = animators.create(owner, {.atlas = atlas}), .tree = tree, .node = node};
    animators.play(torch.animator, "burn");
}

void StudioPlugin::update(float deltaSeconds) {
    const haylen::animation2d::SpriteAnimators2DClient animators(spriteAnimatorsObject);
    animators.update(torch.animator, deltaSeconds);
    animators.show(torch.animator, torch.tree, torch.node);
}
```

A plugin that draws by itself reads the source and the pivot of the frame with `getFrame` and its texture with `getTexture`. The functions `getBoxes` and `getPoints` hand over the hitboxes and the places of the frame, placed as the sprite of the node shows it. The function `makeStateGraphPlayer` plays a [state graph](../core/animation.md#state-graphs-from-plugins) on the animator.

### Animated batches from plugins

The service `haylen.graphics2d.AnimatedBatches2D` makes the crowds of a plugin, as [`animation2d.newAnimatedBatch`](../lua-api/animation2d.md#animatedbatch2d) does for scripts. A batch starts from an atlas, whose animations it takes, or from a texture, and `addAnimation` adds animations by name. The sprites count from 0, and one call adds, moves, plays, removes or draws many of them, so a crowd of thousands costs a plugin a few calls in each frame:

<!-- example
constexpr std::uint32_t kVillagers = 1000;
extern HaylenHandle villagers;
extern varn_dataview* places;
extern HaylenObject batchesObject;
extern HaylenOwner owner;
struct StudioPlugin {
    void addVillagers(HaylenHandle atlas);
    void update(float deltaSeconds);
    void render();
};
-->
```cpp
#include "haylen/2d/graphics/AnimatedBatches2DClient.hpp"

using Batches = haylen::graphics2d::AnimatedBatches2DClient;

void StudioPlugin::addVillagers(HaylenHandle atlas) {
    const Batches batches(batchesObject);
    villagers = batches.create(owner, {.atlas = atlas});

    Batches::Sprite sprite = batches.getDefaults();
    sprite.animation = "walk";
    static_cast<void>(batches.add(villagers, sprite, kVillagers));
}

// The data view holds the `x` and the `y` of every villager.
void StudioPlugin::update(float deltaSeconds) {
    const Batches batches(batchesObject);
    const std::array fields{static_cast<std::uint32_t>(Batches::Field::X), static_cast<std::uint32_t>(Batches::Field::Y)};
    batches.writeFields(villagers, fields, 0, places);
    batches.update(villagers, deltaSeconds);
}

void StudioPlugin::render() {
    const Batches batches(batchesObject);
    Batches::Draw draw = batches.getDefaultDraw();
    draw.layer = 2;
    batches.draw(villagers, draw);
}
```

The function `draw` draws into the canvas that is open, such as one that `Canvases2D.beginWorld` began. The functions `setSpeeds`, `setScales`, `setPartColors` and `seek` take one value for each sprite from a first one on, and `listen` tells which sprites ended a one-shot animation. The function `makeStateGraphPlayer` plays a [state graph](../core/animation.md#state-graphs-from-plugins) on one sprite and stays on it as other sprites leave, and `getInstance` hands the batch to scripts as the `AnimatedBatch2D` that they know.

## Tracks and blend nodes of plugins

A plugin carries values of its own in the clips of characters through tracks, and blends the layers of an animator by a rule of its own through blend nodes. Both are entries that a plugin adds by name in C++ through the services `haylen.animation.Tracks` and `haylen.animation.BlendNodes` of the [plugin contract](../tools/contract.md), and the name starts with the id of the plugin and a dot, such as `effects.glow` or `locomotion.walk`. The interfaces have no dimension, so the animators of 3D can play the same tracks and blend nodes.

A track is a value that animates with the bones, such as the glow of an aura, the volume of a sound or a parameter of a material. A clip of a `.skeleton2d` file keys it under `tracks`, by the name of the track and then by a target, with keys whose `value` is a number or a list of up to four numbers. The pose keeps the value of every target, and crossfades and layers mix it like the turn of a bone. A target that a clip leaves unkeyed holds its rest, the value that the track reports through `getRest` when the skeleton joins the animator, such as the color that a material has of its own, so a crossfade and a layer blend it toward that value as a bone blends toward its rest pose. Once in every update, after every animator moved, the animator hands the track the value of each of its targets, so the plugin applies it in one call for each target and character, and it may start another clip or remove an animator there.

```json
{
    "clips": {
        "charge": {
            "tracks": {
                "effects.glow": {
                    "aura": [{"time": 0, "value": 0}, {"time": 0.5, "value": [1, 0.6, 0.2, 1]}]
                }
            }
        }
    }
}
```

A blend node sets the weights of layers of an animator from a parameter that the app moves, such as walking and running by the speed of a character, or eight directions by a stick. The `blend` of an animator names the blend node and the layers it blends, and its `blendParameter` is the `Vec2` that the node reads. In every update, before any animator moves, the animator hands the node the weights of those layers as one data view, and the node writes a weight from 0 to 1 for each. A rollback through the snapshots keeps the parameter with the rest of the animator.

A script names tracks and blend nodes and never runs one, since a call across the Lua boundary for every update of every animator would cost more than the animation itself. Nothing allocates in an update once the animator has its blend. A track or a blend node that leaves while an animator still plays it fails that animator at its next update with a sentence that names it, so a plugin adds them with the owner of its lifetime.

```cpp
#include <algorithm>
#include <cstdint>
#include <span>
#include <string_view>

#include "haylen/animation/BlendNodeProvider.hpp"
#include "haylen/animation/BlendNodesClient.hpp"
#include "haylen/animation/TrackProvider.hpp"
#include "haylen/animation/TracksClient.hpp"
#include "haylen/core/Engine.hpp"
#include "varn/dataview/DataView.h"

namespace effects_plugin {

class Glow final : public haylen::animation::TrackProvider {
  public:
    void apply(const haylen::animation::TrackClient::Sample& sample) override {
        if (sample.target == "aura") {
            aura = sample.value;
        }
    }

    haylen::math::Vec4 getRest(std::uint64_t, std::uint64_t, std::string_view) override {
        return {0.0F, 0.0F, 0.0F, 1.0F};
    }

    haylen::math::Vec4 aura{};
};

} // namespace effects_plugin

namespace locomotion_plugin {

class Walk final : public haylen::animation::BlendNodeProvider {
  public:
    void evaluate(const haylen::animation::BlendNodeClient::Step& step) override {
        const varn::dataview::DataView view = varn::dataview::DataView::share(step.weights);
        const std::span<float> weights(reinterpret_cast<float*>(view.data()), step.count);
        const float running = std::clamp(step.parameter.x / 4.0F, 0.0F, 1.0F);
        weights[0] = 1.0F - running;
        weights[1] = running;
    }
};

} // namespace locomotion_plugin
```

```cpp
const HaylenHandle glow = engine.getClient<haylen::animation::TracksClient>().add("effects.glow", glowTrack.getClient(), owner);
const HaylenHandle walk = engine.getClient<haylen::animation::BlendNodesClient>().add("locomotion.walk", walkNode.getClient(), owner);
```

```lua
local animation2d = require('haylen.animation2d')
local m = require('haylen.math')

local animator = animation2d.animator(heroNode:component('animator2d'))
local speed = 3
animator:addLayer('walk', {clip = 'walk', weight = 0})
animator:addLayer('run', {clip = 'run', weight = 0})
animator.blend = {node = 'locomotion.walk', layers = {'walk', 'run'}}
animator.blendParameter = m.vec2(speed, 0)
print(animator.pose:channel('effects.glow', 'aura'))
```

## Procedural animation with chains

A `Chain2D` animates with code alone, so a creature needs no images or keys for its motion. A chain is a row of points joined by segments of fixed lengths. It bends in two ways:

- `chain:reach(x, y)` keeps the first point at the root and bends the chain so its last point reaches a target. This suits legs and arms. A `pole` is a point on the side the joints bend toward, such as a point above the knee, so a knee bends the right way.
- `chain:follow(x, y)` moves the first point as a head and drags every other point behind it. This suits bodies, tails, tentacles and ropes, which follow the path of their head like a snake or a centipede.

The `maxBend` limits the bend between two segments in a row, which keeps a body from folding onto itself as it turns. The method `chain:setPoint` places one point, such as a point of a body pushed out of a wall, and the next `reach` or `follow` fixes the lengths from there.

A walking creature keeps its feet planted. It moves a foot only when the body has carried the hip too far from it, a few feet at a time, which makes a gait without a walk cycle. Both ways of bending run in C++ without allocating, so many creatures cost one call per chain in each frame. The critters of the test project step this way.

```lua
local animation2d = require('haylen.animation2d')
local graphics2d = require('haylen.graphics2d')
local input = require('haylen.input')
local scene = require('haylen.scene')

local leg = animation2d.newChain({x = 400, y = 200, lengths = {90, 90}})
local tail = animation2d.newChain({x = 200, y = 300, segments = 24, length = 14, angle = math.pi, maxBend = 0.5})

scene.push({
    update = function(self, dt)
        local x, y = input.mousePosition()
        leg:reach(x, y, {pole = {400, 0}})
        tail:follow(x, y)
    end,
    render = function(self)
        graphics2d.beginScreen()
        for index = 1, tail.size - 1 do
            local x1, y1 = tail:point(index)
            local x2, y2 = tail:point(index + 1)
            graphics2d.drawLine(x1, y1, x2, y2, 18 - index * 0.5, '#FF35B37E')
        end
    end,
})
```

## Atlases at run time

Sprites draw together in one batch only when they share a texture. Art that comes from many files, such as equipment that the player picks, would break batches. An `AtlasBuilder2D` packs images and whole atlases into one texture while the app runs, so they draw from one texture and batch together, as the [rendering guide](../graphics/rendering.md#textures-and-atlases) explains.

When it packs, the builder:

- Trims the transparent border of every frame, and keeps where the frame sat in its untrimmed frame, so its pivot stays.
- Shares one place between frames that show the same pixels.
- Pads every frame and repeats its edge pixels outward, so neighbors never bleed into each other when the texture is scaled.
- Bleeds the colors of an atlas with the `'linear'` filter into its transparent pixels, so edges stay clean.
- Traces, when `outlineCorners` asks for it, the alpha of every frame into a convex outline of a few corners, which the sprites of the frame draw instead of their rectangles, as the [graphics guide](graphics.md#outlines-of-frames) explains.

The method `builder:addAtlas` adds a whole atlas with its animations under a name prefix, and `atlas:subset(prefix)` gives back the part of one character. The method `builder:buildAsync` packs on worker threads without holding up the frame. Use a builder for art that the app combines while it runs, and pack fixed art ahead of time with an art tool.

```lua
local animation2d = require('haylen.animation2d')
local assets = require('haylen.assets')
local async = require('async')

async.spawn(function()
    local builder = animation2d.newAtlasBuilder()
    for _, name in ipairs({'knight', 'archer'}) do
        local atlas = assets.loadAsync('units/' .. name .. '.json', 'spriteAtlas2d', {filter = 'linear'}):await()
        builder:addAtlas(name .. '/', atlas, assets.loadAsync('units/' .. name .. '.png', 'image'):await())
    end
    local packed = builder:buildAsync({padding = 4, extrude = 2, outlineCorners = 8, filter = 'linear'}):await()
    local knight = packed:subset('knight/')
    print(#packed:frameNames(), knight:animation('run').frameCount)
end)
```

## Performance

Animated batches and animators do their work in C++. A batch advances a large crowd on the job system, and an animator allocates nothing once its buffers have grown. An app with many animated characters keeps them in batches, and keeps sprite animators for the few characters whose code reacts to every frame.

The command `haylen engine bench --suite animation2d` measures this on the headless platform. These are the numbers of an Apple M5 Pro in Release with 15 workers:

| Scene | Average ms per frame |
| --- | --- |
| Animated batch of 100,000 sprites, one thread | 0.930 |
| Animated batch of 100,000 sprites, job system | 0.191 |
| 2,000 units with one sprite animator each, updated from Lua | 0.232 |
| 2,000 units of one animated batch, updated from Lua | 0.017 |

## From C++

The C++ types live in `haylen/2d/animation/`, in the namespace `haylen::animation2d`: `SpriteAnimation2D`, `SpriteFrame2D`, `SpriteAnimator2D`, `BatchAnimator2D`, `Skeleton2D`, `Clip2D`, `Pose2D`, `Animator2D`, `SkeletonModifier2D`, `SkeletonModifiers2D`, `ModifierPose2D`, `ClipPlayer2D`, `SpriteAtlas2D`, `AtlasBuilder2D` and `Chain2D`. The loop modes, the modes of layers, the events and the state graphs are the shared types `animation::Loop`, `animation::LayerMode`, `animation::Event` and `animation::StateGraph` of [`haylen/animation/`](../core/animation.md), and each player of 2D has a nested `StateGraphTarget` that a state graph player drives. Their signals, such as `eventFired` and `completed`, take slots with an owner. An `Animator2D` is the handle of the `animator2d` component of a node, made from the `nodes::Component` that `addComponent` returns with the type of `Animation2DPlugin::getAnimatorType`, and its `onEvent` and `onComplete` take slots with an owner too. The renderer of 2D draws them: `graphics2d::AtlasRegion2D` shows a frame on a sprite, `graphics2d::AnimatedBatch2D` draws the sprites that a `BatchAnimator2D` plays and `graphics2d::SkeletonRenderer2D` draws a `Pose2D`, which the `skeleton2d` component draws for the animator of its node, as the [graphics guide](graphics.md#atlas-frames-on-sprites) explains.

```cpp
#include "haylen/2d/animation/SpriteAnimation2D.hpp"
#include "haylen/2d/animation/SpriteAnimator2D.hpp"
#include "haylen/2d/graphics/AtlasRegion2D.hpp"
#include "haylen/2d/graphics/Camera2D.hpp"
#include "haylen/2d/graphics/Graphics2DPlugin.hpp"
#include "haylen/2d/graphics/Renderer2D.hpp"
#include "haylen/2d/graphics/Sprite2D.hpp"
#include "haylen/assets/Manager.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/core/Scene.hpp"
#include "haylen/core/Variant.hpp"

class Runner final : public haylen::core::Scene {
  public:
    void enter(haylen::core::Engine& engine, const haylen::core::Variant&) override {
        sheet = engine.getAssets().load<haylen::graphics::Texture>("texture", "sprites/knight/run.png");
        animator.add("run", haylen::animation2d::SpriteAnimation2D::fromGrid(sheet, {.frameSize = {192.0F, 192.0F}, .framesPerSecond = 12.0F}));
        animator.play("run");
    }

    void update(haylen::core::Engine& engine, float deltaSeconds) override {
        animator.update(deltaSeconds);
        if (const haylen::animation2d::SpriteFrame2D* shown = animator.getShownFrame()) {
            haylen::graphics2d::AtlasRegion2D(*shown).apply(hero, sheet, animator.pivot);
        }
    }

    void render(haylen::core::Engine& engine) override {
        haylen::graphics2d::Renderer2D& renderer = engine.getService<haylen::graphics2d::Renderer2D>();
        renderer.beginWorld(camera);
        renderer.draw(hero);
    }

  private:
    haylen::graphics::Texture sheet;
    haylen::animation2d::SpriteAnimator2D animator;
    haylen::graphics2d::Sprite2D hero;
    haylen::graphics2d::Camera2D camera;
};
```
