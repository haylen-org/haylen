# 📖 `haylen.animation`

The module `haylen.animation` holds what the animation of both dimensions shares: the state graphs that pick the clips of a character from its parameters, and the loop modes, interpolations and event tables that every animation object of [`haylen.animation2d`](animation2d.md) and [`haylen.animation3d`](animation3d.md) speaks. The [animation guide](../core/animation.md) explains how states, blend spaces and transitions work and which object of each dimension plays them.

```lua
local animation = require('haylen.animation')
```

## Functions

The module has this function.

| Function | Returns | Section |
| --- | --- | --- |
| [`animation.newStateGraph(description)`](#animationnewstategraphdescription) | A state graph | [StateGraph](#stategraph) |

### Loop modes

Clips, sprite animations and the options of players take these loop names:

| Name | Behavior |
| --- | --- |
| `'loop'` | Starts again from the other end after the last frame or key. |
| `'once'` | Stops on the end and reports `complete`. |
| `'pingPong'` | Plays forward and then backward, without showing the end frames twice in a row. |

### Interpolations

The keys of a [track of 3D](animation3d.md#track3d) come between two keys in one of these ways, and the curves of the keys of a [`.skeleton2d` file](animation2d.md#skeleton-files) take `'step'` and `'linear'` with the same meaning, the name of an easing or the four numbers of a Bezier curve:

| Name | Behavior |
| --- | --- |
| `'step'` | Holds the value of the key before until the next key. |
| `'linear'` | Moves in a straight line, the shortest arc for rotations. |
| `'cubicSpline'` | Follows a cubic Hermite spline through the tangents of the keys. |
| `'bezier'` | Follows a cubic Bezier curve through the handles of the keys. |

### Event tables

Every animation object listens with `object:on(event, listener, {owner})` and calls the listener with one table of these fields:

| Field | Type | Meaning |
| --- | --- | --- |
| `name` | string | The name of the event for `event`, and the name of the clip, the animation or the timeline for `frame`, `complete` and `cameraCut`. |
| `time` | number | The time in the clip, in seconds, or in ticks for a sprite animation that counts them. |
| `data` | any | The data of the event, such as a table that a clip file gives it, absent without one. |
| `frame` | integer | The frame of a sprite animation, counted from 1, absent for the clips of skeletons and of 3D. |
| `camera` | Node3D | The camera node of the `cameraCut` of a [timeline player](animation3d.md#timelineplayer3d), absent for every other event. |

The listener ends with its `owner`, or with the default owner without one. The listeners of a sprite animator, an animated batch, a clip player, a timeline player and a state graph player belong to that object when there is neither, so a listener that refers to the scene of its object never keeps the scene alive. The call returns a [`Connection`](signal.md#connection). Listeners run inside the update of the object that passed the event, so an error of a listener reaches the code that updates it.

```lua
local animation2d = require('haylen.animation2d')
local assets = require('haylen.assets')
local log = require('haylen.log')

local skeleton = assets.load('animation/puppet.skeleton2d')
local walk = animation2d.newClipPlayer(skeleton, 'walk')
walk:on('event', function(event)
    log.info('The event ' .. event.name .. ' fired at ' .. event.time .. ' seconds.')
end)
walk:update(0.5)
```

### State graph descriptions

A state graph description is a table, or a JSON file with the same keys, that [`animation.newStateGraph`](#animationnewstategraphdescription) reads. A file with the extension `.animgraph` loads as the asset type `stateGraph`, which reloads in development into the players that play it, as [reloading a graph](../core/animation.md#reloading-a-graph) explains. The [state graphs section of the guide](../core/animation.md#state-graphs) explains how transitions fire, how blend spaces turn and how blend trees mix clips.

| Key | Meaning |
| --- | --- |
| `parameters` | Parameters by name with their starting value: a number, a boolean, `'trigger'`, or a vector such as `{0, 1}`. |
| `trees` | Named [blend trees](#blend-tree-nodes) by name, which the nodes `{node = 'tree', tree = '<name>'}` of the trees of states take in, so many states share one tree. |
| `states` | States by name. A name is not empty, holds no `/` and is not `'any'`. Each state has one of these: `clip`, the clip it plays, the `points` of a blend space, a list of two points or more that each have `clip` and `at`, a vector that points away from zero, with `by`, the vector parameter whose direction picks the point, `tree`, a [blend tree](#blend-tree-nodes) that mixes clips, or `machine`, a machine of states of its own with `states`, `initial` and `transitions`, whose states the graph names as `'<machine>/<state>'`. |
| `initial` | The state a player starts in, or the first state by name without one. The name of a machine starts in the initial state of that machine. |
| `transitions` | A list of transitions. Each has `to`, the state it enters, or a machine, which enters its initial state, `from`, a state, a machine, which stands for every state inside it, or `'any'` (the default) for every other state of the machine of the transition, `when`, a condition, `exitShare`, the share of one pass of the clip of the state that must have played (`0` by default), where `1` waits for the end of the clip, `fade`, the seconds a target that blends clips crossfades, `curve`, the [easing](tween.md#easing) that the share of the new clip follows through the fade (`'linear'` by default), `sync`, which starts the new clip at the share of one pass that the clip before reached and keeps the clip before at the share of the new one until the fade ends, so a walk turns into a run in step (`false` by default), and `priority`, a whole number. A player tries the transitions of the higher priority first (`0` by default), the transitions of an outer machine before those of a machine inside it among one priority, and the order of the description among the rest. |

A condition compares parameters and numbers, such as `-0.5`, with `==`, `~=` (or `!=`), `<`, `<=`, `>` and `>=`. It reads a boolean or a trigger alone, reads the parts of a vector as `name.x` and `name.y`, takes the words `true` and `false`, and joins terms with `and`, `or`, `not` and parentheses, such as `'speed > 0.1 and not crouching'`.

```json
{
    "parameters": {"moving": false, "facing": [0, 1], "wave": "trigger"},
    "states": {
        "idle": {"clip": "idle"},
        "wave": {"clip": "wave"},
        "walk": {"by": "facing", "points": [{"clip": "walkDown", "at": [0, 1]}, {"clip": "walkUp", "at": [0, -1]}, {"clip": "walkLeft", "at": [-1, 0]}, {"clip": "walkRight", "at": [1, 0]}]}
    },
    "transitions": [
        {"from": "idle", "to": "walk", "when": "moving"},
        {"from": "walk", "to": "idle", "when": "not moving", "exitShare": 0.5},
        {"from": "idle", "to": "wave", "when": "wave"},
        {"from": "wave", "to": "idle", "exitShare": 1}
    ]
}
```

### Blend tree nodes

A blend tree is a node, which is the name of a clip, or a table with `node`, the kind of the node, and its keys. Every node takes `mask`, the weights from 0 to 1 of the bones that the clips under it move by their names, which multiply the masks of the nodes above it, so a bone that one of them leaves out moves with none. A key that reads a number takes `by`, the name of a number parameter, or a constant, one of the two. A tree plays on an [`Animator2D`](animation2d.md#animator2d) or an [`Animator3D`](animation3d.md#animator3d).

| Node | Keys | What it plays |
| --- | --- | --- |
| `clip` | `clip`, the name of the clip, `speed`, its speed (`1` by default, negative to play backward), and `loop`, its [loop mode](#loop-modes) (`'loop'` by default). | The clip, which a string alone names too. |
| `blend2` | `inputs`, two nodes, `by`, a number parameter from 0 to 1, and `sync`. | The first input at 0, the second at 1 and both by their shares between. |
| `blend3` | `inputs`, three nodes, `by`, a number parameter from -1 to 1, and `sync`. | The first input at -1, the second at 0 and the third at 1, such as a lean to the left and the right. |
| `add` | `base` and `additive`, two nodes, and `by` or `weight`, from 0 to 1. | The base, with the additive input added to it by the weight, such as a breath over any pose. |
| `oneShot` | `base` and `shot`, two nodes, `fire`, a trigger parameter, and `fadeIn` and `fadeOut`, in seconds (`0.15` by default). | The base, until the trigger fires the shot, which fades in over the base and out again before one pass of its first clip ends, and which consumes the trigger. A shot that fires again while it plays starts over and keeps the part of the pose that it holds. |
| `timeScale` | `input`, a node, and `by` or `scale`. | The input, with its clips at the speed times the scale. |
| `seek` | `input`, a node, and `by`, a number parameter. | The input, whose clips jump to the seconds of the parameter once it is 0 or more, which then reads `-1` again. Seconds past the end of a clip wrap around a clip that loops and stop at the end of one that plays once. |
| `select` | `inputs`, two nodes or more, `by`, a number parameter, `fade`, in seconds, and `sync`. | The input of the whole part of the number, which crossfades from the input before over the fade and starts its clips from their start, or from their end while they play backward, or keeps them in step with `sync`. |
| `blendSpace` | `points`, each with `input`, a node, and `at`, `by`, a parameter, and `sync`. Points at numbers, two or more, make a line that a number parameter reads, and points at vectors, three or more that span an area, make a plane that a vector parameter reads. | On a line, the two points around the number, by their distance, or the point at an end past it. On a plane, the corners of the triangle that holds the vector, of the triangles that join the points, by their barycentric weights, or the two ends of the nearest edge outside them. |
| `tree` | `tree`, the name of a tree of `trees`. | The named tree, which takes in no tree inside itself. |

The clips under a node with `sync = true` keep step: the heaviest of them leads, the others follow its share of a pass, and only the leader reports its events.

```lua
local animation = require('haylen.animation')

local graph = animation.newStateGraph({
    parameters = {speed = 0, move = {0, 0}, wave = 'trigger'},
    trees = {
        locomotion = {node = 'blendSpace', by = 'speed', sync = true, points = {{input = 'idle', at = 0}, {input = 'walk', at = 1.5}, {input = 'run', at = 5}}},
    },
    states = {
        ground = {tree = {node = 'oneShot', fire = 'wave', base = {node = 'tree', tree = 'locomotion'}, shot = {node = 'clip', clip = 'wave', mask = {spine = 1, armRight = 1}}}},
        strafe = {tree = {node = 'blendSpace', by = 'move', points = {{input = 'idle', at = {0, 0}}, {input = 'forward', at = {0, 1}}, {input = 'back', at = {0, -1}}, {input = 'left', at = {-1, 0}}, {input = 'right', at = {1, 0}}}}},
    },
})
```

## StateGraph

A `StateGraph` is a checked [description](#state-graph-descriptions) of states, made by `animation.newStateGraph`, which any number of players share.

### animation.newStateGraph(description)

Creates a [`StateGraph`](#stategraph) from a [description](#state-graph-descriptions) table, or from the package path of a file with the same keys, such as a `.animgraph` file, which loads as the asset `stateGraph`, so every graph of one path is the same object, and checks it once.

```lua
local animation = require('haylen.animation')

local graph = animation.newStateGraph({
    parameters = {speed = 0, jump = 'trigger'},
    states = {idle = {clip = 'idle'}, run = {clip = 'run'}, jump = {clip = 'jump'}},
    initial = 'idle',
    transitions = {
        {from = 'idle', to = 'run', when = 'speed > 0.1', fade = 0.2, curve = 'sineInOut', sync = true},
        {from = 'run', to = 'idle', when = 'speed <= 0.1'},
        {to = 'jump', when = 'jump'},
        {from = 'jump', to = 'idle', exitShare = 1, fade = 0.1},
    },
})
local villager = animation.newStateGraph('animation/villager.animgraph')
print(#graph.states, graph.parameters.jump)
```

### Properties

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `states` | table | read | The names of the states, with the machines that hold them in front, such as `'ground/idle'`. |
| `parameters` | table | read | The kind of each parameter by its name: `'number'`, `'boolean'`, `'trigger'` or `'vector'`. |

### graph:newPlayer(target, options)

Returns a [`StateGraphPlayer`](#stategraphplayer) that runs the graph on a target, which starts in the initial state and plays its clip. The target and the keys of the optional table `options` are one of these:

| Target | Options | What the states play |
| --- | --- | --- |
| A [`SpriteAnimator2D`](animation2d.md#spriteanimator2d) | None. | Its sprite animations, which change at once. |
| An [`AnimatedBatch2D`](animation2d.md#animatedbatch2d) | `sprite`, the number of one of its sprites. | The animations of that sprite, which change at once. The player stays on its sprite as the sprites before it leave the batch. |
| An [`Animator2D`](animation2d.md#animator2d) | `layer`, the name of one of its layers, or none for its clip. | Its clip or the clip of that layer, which crossfade by the `fade` of each transition, and on its clip the [blend trees](#blend-tree-nodes). |
| An [`Animator3D`](animation3d.md#animator3d) | None. | Its clips, which crossfade by the `fade` of each transition, and every [blend tree](#blend-tree-nodes). |

Another target raises `A state graph plays on a sprite animator, an animated batch, a 2D animator or a 3D animator.`, a target without a clip that a state plays raises `The state graph plays the clip "<name>", which its target lacks.`, a target that shows one clip at a time, such as a sprite animator or a layer of an `Animator2D`, raises `The state "<name>" plays a blend tree, which its target cannot blend, since it shows one clip at a time. Play the tree on a 2D or a 3D animator.` for a state with a tree.

```lua
local animation = require('haylen.animation')
local animation2d = require('haylen.animation2d')
local assets = require('haylen.assets')
local nodes = require('haylen.nodes')
local nodes2d = require('haylen.nodes2d')

local graph = animation.newStateGraph('animation/villager.animgraph')
local nodesWorld = nodes.newWorld()
local tree = nodes2d.tree(nodesWorld)
local villager = tree:add({name = 'villager', components = {skeleton2d = {}}})
local animator = animation2d.animator(villager:addComponent('animator2d'))
animator.skeleton = assets.load('animation/puppet.skeleton2d')
animator:addLayer('arms', {clip = 'rest'})
local legs = graph:newPlayer(animator)
local arms = graph:newPlayer(animator, {layer = 'arms'})
print(legs.state, arms.state)
```

## StateGraphPlayer

A `StateGraphPlayer` keeps the parameter values and the state of one character. It switches the clips of its target and never advances it, so the app updates its sprite animator or batch as usual, and the node trees move the animators of nodes. Parameters are stored by index and the conditions of the graph are evaluated in C++, so a player that has no source of parameters of Lua calls Lua only for its changes of state.

### Properties

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `state` | string | read | The current state. |
| `stateTime` | number | read | The time the state has lasted, from the `dt` of the updates. |
| `clip` | string | read | The clip the state plays, the one of the current point in a blend space, or the heaviest clip of a blend tree, which measures its exit shares. |
| `traveling` | boolean | read | Whether the player follows a way that `player:travel` set. |

### player:set(name, value)

Sets a parameter by its kind: a number, a boolean, a vector as a `Vec2` or a table of two numbers, or `true` to set a trigger. A parameter the graph lacks raises `The state graph has no parameter "<name>".`

### player:get(name)

Returns the value of a parameter by its kind. A trigger reads as `false`. A parameter the graph lacks raises `The state graph has no parameter "<name>".`

### player:trigger(name)

Sets a trigger, which stays set until a transition whose condition reads it fires. A parameter of another kind raises `The parameter "<name>" is a <kind>, not a trigger.`

### player:update(dt)

Turns a blend space to the point of its vector, takes at most one transition, and hands the target the clips of the blend trees that play with their weights. The player of a sprite that left its animated batch raises `The sprite that the state graph plays on left its animated batch, so its player moves nothing. Let go of the player.`, and so does `player:enter`.

### player:enter(state)

Enters a state, or the initial state of a machine, at once, from its start, and ends a way that `player:travel` follows. A state the graph lacks raises `The state graph has no state "<name>".`

### player:travel(state)

Moves toward a state, or the initial state of a machine, along the fewest transitions of the graph. Each update takes the next transition of the way once the exit share of its state played, whatever its condition says, with its fade, while the other transitions wait until the player arrives, and `player:enter` ends the way. A state the graph lacks raises `The state graph has no state "<name>".`, and a state that no transitions lead to raises `No transitions of the state graph lead from the state "<from>" to "<to>".`

```lua
player:travel('ground/crouch')
print(player.traveling)
```

### player:on(event, listener, options)

Listens to an event of the player and returns a `Connection`. The optional table `options` takes `owner`, and without one the listener takes the default owner. Another event raises `The state graph player has no event "<event>". Its events are "stateChanged" and "update".`

| Event | Listener | When |
| --- | --- | --- |
| `stateChanged` | `function(event)` | The player left the state `event.from` and entered the state `event.to`. |
| `update` | `function(seconds)` | An update starts, before it reads a parameter. The listener is a source of parameters, which sets with `player:set` the parameters of a condition that the conditions of the graph cannot express, such as a value that a query of the world finds. It runs once for each update of the player, never for each clip, frame or bone, so its cost is one call of Lua for each player in each update. |

```lua
local animation = require('haylen.animation')
local animation2d = require('haylen.animation2d')
local assets = require('haylen.assets')
local scene = require('haylen.scene')

local graph = animation.newStateGraph('animation/villager.animgraph')
local atlas = assets.load('units/villager.json', 'spriteAtlas2d')
local animations = {}
for _, name in ipairs(atlas:animationNames()) do
    animations[name] = atlas:animation(name)
end
local crowd = animation2d.newAnimatedBatch(atlas.texture, animations)
crowd:add({x = 100, y = 100})
local villager = graph:newPlayer(crowd, {sprite = 1})

scene.push({
    enter = function(self)
        villager:on('stateChanged', function(event) print(event.from .. ' to ' .. event.to) end, {owner = self})
        villager:set('moving', true)
        villager:trigger('wave')
        print(villager:get('moving'))
    end,
    update = function(self, dt)
        villager:update(dt)
        crowd:update(dt)
        if villager.stateTime > 10 then
            villager:enter('idle')
        end
        print(villager.state, villager.clip)
    end,
})
```

## Errors

A description with a mistake raises a sentence that names the key at fault, such as `The key "transitions[0].to" of the table of "animation.newStateGraph" names no state or machine of the graph.` for a table, where a list counts its items from 0, or `The key "states.walk" of "animation/villager.animgraph" plays a "clip", the "points" of a blend space or a "tree", or holds a "machine", one of them.` for a file. The key ends with one of these reasons, or with what its value needs.

| Reason | Cause |
| --- | --- |
| `has the unknown key "<key>". It takes <keys>.` | A table of the description holds a key that it does not take. |
| `needs a number, a boolean, "trigger" or a vector of two numbers, not <value>.` | A parameter starts with another value. |
| `needs one state or more, not {}.` | A machine holds no state. |
| `needs another name, since no state takes the name "any", which a transition from every other state names, an empty name or a "/", which joins the names of machines and their states.` | A state has a name that no state takes. |
| `plays a "clip", the "points" of a blend space or a "tree", or holds a "machine", one of them.` | A state has none or several of them. |
| `needs the name of a <kind> parameter, not <value>.` | The `by` of a blend space or of a node, or the `fire` of a one-shot, names no parameter of the kind it reads. |
| `needs a list of two points or more, not <value>.` | A blend space has fewer points. |
| `points nowhere, while a directional blend space picks its points by their directions.` | A point of a directional blend space is at zero. |
| `names no state or machine of the graph.` | The `initial` or the `from` or `to` of a transition names no state or machine. |
| `needs the name of a clip, not "".` | A clip node names no clip. |
| `needs a list of two inputs, not <value>.`, `needs a list of three inputs, not <value>.` and `needs a list of two inputs or more, not <value>.` | A `blend2`, a `blend3` or a `select` has another number of inputs. |
| `takes "by" or "<key>", one of the two.` | A node has both a parameter and a constant for one number. |
| `needs the weights of one bone or more, not {}.` | A mask weighs no bone. |
| `shares no bone with the masks of the nodes above it, so the clips under it would move nothing.` | A mask leaves no bone that the masks above it move. |
| `repeats the place of a point before it, so the blend space cannot tell the two apart.` | Two points of a blend space of a tree are at one place. |
| `lies on one line, while a blend space of two dimensions needs three points or more that span an area.` | The vectors of the points of a `blendSpace` lie on one line. |
| `names no tree of "trees".` | A `tree` node names a tree that the description lacks. |
| `takes in the tree "<name>" inside itself, which would never end.` | A named tree takes itself in, directly or through other trees. |
| `makes the tree grow past 4096 nodes. Take subtrees in fewer times.` | A tree with the trees it takes in holds too many nodes. |
| `ends too early.`, `misses a closing parenthesis.`, `has an unexpected "<text>".`, `has a number it cannot read, "<text>".`, `names the unknown parameter "<name>".`, `reads the vector "<name>" without ".x" or ".y".` and `reads a component of "<name>", which is no vector.` | The condition of `when` does not read. |

| Message | Cause |
| --- | --- |
| `A state graph plays on a sprite animator, an animated batch, a 2D animator or a 3D animator.` | Raised by `graph:newPlayer`, as its section explains. |
| `The state graph plays the clip "<name>", which its target lacks.` | Raised by `graph:newPlayer`, as its section explains. |
| `The state "<name>" plays a blend tree, which its target cannot blend, since it shows one clip at a time. Play the tree on a 2D or a 3D animator.` | Raised by `graph:newPlayer`, as its section explains. |
| `The state graph has no parameter "<name>".` | Raised by `player:set` and `player:get`, as their sections explain. |
| `The parameter "<name>" is a <kind>, not a trigger.` | Raised by `player:trigger`, as its section explains. |
| `The state graph has no state "<name>".` | Raised by `player:enter` and `player:travel`, as their sections explain. |
| `No transitions of the state graph lead from the state "<from>" to "<to>".` | Raised by `player:travel`, as its section explains. |
| `The state graph player has no event "<event>". Its events are "stateChanged" and "update".` | Raised by `player:on`, as its section explains. |
