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

The keys of a [track of 3D](animation3d.md#track3d) come between two keys in one of these ways, and the curves of the keys of a [`.skeleton` file](animation2d.md#skeleton-files) take `'step'` and `'linear'` with the same meaning, the name of an easing or the four numbers of a Bezier curve:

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
| `name` | string | The name of the event for `event`, and the name of the clip or the animation for `frame` and `complete`. |
| `time` | number | The time in the clip, in seconds, or in ticks for a sprite animation that counts them. |
| `data` | any | The data of the event, such as a table that a clip file gives it, absent without one. |
| `frame` | integer | The frame of a sprite animation, counted from 1, absent for the clips of skeletons and of 3D. |

The listener ends with its `owner`, or with the default owner without one, and the call returns a [`Connection`](signal.md#connection). Listeners run inside the update of the object that passed the event, so an error of a listener reaches the code that updates it.

```lua
local animation2d = require('haylen.animation2d')
local assets = require('haylen.assets')
local log = require('haylen.log')

local skeleton = assets.load('animation/puppet.skeleton')
local walk = animation2d.newClipPlayer(skeleton, 'walk')
walk:on('event', function(event)
    log.info('The event ' .. event.name .. ' fired at ' .. event.time .. ' seconds.')
end)
walk:update(0.5)
```

### State graph descriptions

A state graph description is a table, or a JSON file with the same keys, that [`animation.newStateGraph`](#animationnewstategraphdescription) reads. The [state graphs section of the guide](../core/animation.md#state-graphs) explains how transitions fire and how blend spaces turn.

| Key | Meaning |
| --- | --- |
| `parameters` | Parameters by name with their starting value: a number, a boolean, `'trigger'`, or a vector such as `{0, 1}`. |
| `states` | States by name, where no state takes the name `'any'`. Each has `clip`, the clip it plays, or the `points` of a blend space, a list of two points or more that each have `clip` and `at`, a vector that points away from zero, with `by`, the vector parameter whose direction picks the point. |
| `initial` | The state a player starts in, or the first state by name without one. |
| `transitions` | A list of transitions, tried in order. Each has `to`, the state it enters, `from`, a state or `'any'` (the default) for every other state, `when`, a condition, `exitTime`, the share of one pass of the clip of the state that must have played (`0` by default), `atEnd = true`, which is an exit time of 1, `fade`, the seconds a target that blends clips crossfades, `curve`, the [easing](tween.md#easing) that the share of the new clip follows through the fade (`'linear'` by default), and `sync`, which starts the new clip at the share of one pass that the clip before reached and keeps the clip before at the share of the new one until the fade ends, so a walk turns into a run in step (`false` by default). |

A condition compares parameters and numbers with `==`, `~=` (or `!=`), `<`, `<=`, `>` and `>=`. It reads a boolean or a trigger alone, reads the parts of a vector as `name.x` and `name.y`, takes the words `true` and `false`, and joins terms with `and`, `or`, `not` and parentheses, such as `'speed > 0.1 and not crouching'`.

A description with a mistake raises one of these errors, where `<n>` is the number of a transition:

- `A state graph description must be an object with "parameters", "states" and "transitions".` and `Unknown option "<key>".`
- `The parameter "<name>" must start as a number, a boolean, "trigger" or a vector of two numbers.`
- `A state graph needs at least one state.`
- `No state takes the name "any", since a transition from "any" leaves every other state.`
- `The state "<name>" must be an object with a "clip" or the "points" of a blend space.`, `The state "<name>" has the unknown key "<key>".` and `The state "<name>" plays a "clip" or the "points" of a blend space, one of the two.`
- `The blend space of the state "<name>" needs "by", the name of a vector parameter.` and `The blend space of the state "<name>" needs a list of two points or more in "points".`
- `The point <n> of the state "<name>" needs a "clip" and "at", a vector of two numbers that points away from zero, since a blend space picks its points by their directions.`
- `The initial state "<name>" does not exist.`
- `The transition <n> must be an object with "from" and "to".` and `The transition <n> has the unknown key "<key>".`
- `The transition <n> starts from the unknown state "<name>".` and `The transition <n> goes to the unknown state "<name>".`
- `The transition <n> needs an exit time and a fade of at least 0.`
- `The transition <n> needs a "curve" that names an easing, such as "sineInOut".` and `The transition <n> needs a "sync" of true or false.`
- `The condition "<text>" of the transition <n> <problem>.`, where `<problem>` is `ends too early`, `misses a closing parenthesis`, `has an unexpected "<text>"`, `has a number it cannot read, "<text>"`, `names the unknown parameter "<name>"`, `reads the vector "<name>" without ".x" or ".y"` or `reads a component of "<name>", which is no vector`.

```json
{
    "parameters": {"moving": false, "facing": [0, 1]},
    "states": {
        "idle": {"clip": "idle"},
        "walk": {"by": "facing", "points": [{"clip": "walkDown", "at": [0, 1]}, {"clip": "walkUp", "at": [0, -1]}, {"clip": "walkLeft", "at": [-1, 0]}, {"clip": "walkRight", "at": [1, 0]}]}
    },
    "transitions": [
        {"from": "idle", "to": "walk", "when": "moving"},
        {"from": "walk", "to": "idle", "when": "not moving", "exitTime": 0.5}
    ]
}
```

## StateGraph

A `StateGraph` is a checked [description](#state-graph-descriptions) of states, made by `animation.newStateGraph`, which any number of players share.

### animation.newStateGraph(description)

Creates a [`StateGraph`](#stategraph) from a [description](#state-graph-descriptions) table, or from the package path of a JSON file with the same keys, and checks it once.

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
        {from = 'jump', to = 'idle', atEnd = true, fade = 0.1},
    },
})
local villager = animation.newStateGraph('animation/villager.graph.json')
print(#graph.states, graph.parameters.jump)
```

### Properties

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `states` | table | read | The names of the states. |
| `parameters` | table | read | The kind of each parameter by its name: `'number'`, `'boolean'`, `'trigger'` or `'vector'`. |

### graph:newPlayer(target, options)

Returns a [`StateGraphPlayer`](#stategraphplayer) that runs the graph on a target, which starts in the initial state and plays its clip. The target and the keys of the optional table `options` are one of these:

| Target | Options | What the states play |
| --- | --- | --- |
| A [`SpriteAnimator2D`](animation2d.md#spriteanimator2d) | None. | Its sprite animations, which change at once. |
| An [`AnimatedBatch`](animation2d.md#animatedbatch) | `sprite`, the number of one of its sprites. | The animations of that sprite, which change at once. |
| An [`Animator2D`](animation2d.md#animator2d) | `layer`, the name of one of its layers, or none for its clip. | Its clip or the clip of that layer, which crossfade by the `fade` of each transition. |
| An [`Animator3D`](animation3d.md#animator3d) | None. | Its clips, which crossfade by the `fade` of each transition. |

Another target raises `A state graph plays on a sprite animator, an animated batch, a 2D animator or a 3D animator.`, and a target without a clip that a state plays raises `The state graph plays the clip "<name>", which its target lacks.`

```lua
local animation = require('haylen.animation')
local animation2d = require('haylen.animation2d')
local assets = require('haylen.assets')
local nodes = require('haylen.nodes')
local nodes2d = require('haylen.nodes2d')

local graph = animation.newStateGraph('animation/villager.graph.json')
local nodesWorld = nodes.newWorld()
local tree = nodes2d.tree(nodesWorld)
local villager = tree:add({name = 'villager', components = {skeleton2d = {}}})
local animator = animation2d.animator(villager:addComponent('animator2d'))
animator.skeleton = assets.load('animation/puppet.skeleton')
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
| `clip` | string | read | The clip the state plays, the one of the current point in a blend space. |

### player:set(name, value)

Sets a parameter by its kind: a number, a boolean, a vector as a `Vec2` or a table of two numbers, or `true` to set a trigger. A parameter the graph lacks raises `The state graph has no parameter "<name>".`

### player:get(name)

Returns the value of a parameter by its kind. A trigger reads as `false`. A parameter the graph lacks raises `The state graph has no parameter "<name>".`

### player:trigger(name)

Sets a trigger, which stays set until a transition whose condition reads it fires. A parameter of another kind raises `The parameter "<name>" is a <kind>, not a trigger.`

### player:update(dt)

Turns a blend space to the point of its vector and takes at most one transition.

### player:enter(state)

Enters a state at once, from its start. A state the graph lacks raises `The state graph has no state "<name>".`

### player:on(event, listener, options)

Listens to an event of the player and returns a `Connection`. The optional table `options` takes `owner`, and without one the listener takes the default owner. Another event raises `The state graph player has no event "<event>". Its events are "stateChanged" and "update".`

| Event | Listener | When |
| --- | --- | --- |
| `stateChanged` | `function(from, to)` | The player left the state `from` and entered the state `to`. |
| `update` | `function(seconds)` | An update starts, before it reads a parameter. The listener is a source of parameters, which sets with `player:set` the parameters of a condition that the conditions of the graph cannot express, such as a value that a query of the world finds. It runs once for each update of the player, never for each clip, frame or bone, so its cost is one call of Lua for each player in each update. |

```lua
local animation = require('haylen.animation')
local animation2d = require('haylen.animation2d')
local assets = require('haylen.assets')
local scene = require('haylen.scene')

local graph = animation.newStateGraph('animation/villager.graph.json')
local atlas = assets.load('units/villager.json', 'spriteAtlas2d')
local crowd = animation2d.newAnimatedBatch(atlas.texture, {idle = atlas:animation('idle'), walk = atlas:animation('walk')})
crowd:add({x = 100, y = 100})
local villager = graph:newPlayer(crowd, {sprite = 1})

scene.push({
    enter = function(self)
        villager:on('stateChanged', function(from, to) print(from .. ' to ' .. to) end, {owner = self})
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

| Message | Cause |
| --- | --- |
| `A state graph description must be an object with "parameters", "states" and "transitions".` | Raised by [State graph descriptions](#state-graph-descriptions), as its section explains. |
| `Unknown option "<key>".` | Raised by [State graph descriptions](#state-graph-descriptions), as its section explains. |
| `The parameter "<name>" must start as a number, a boolean, "trigger" or a vector of two numbers.` | Raised by [State graph descriptions](#state-graph-descriptions), as its section explains. |
| `A state graph needs at least one state.` | Raised by [State graph descriptions](#state-graph-descriptions), as its section explains. |
| `No state takes the name "any", since a transition from "any" leaves every other state.` | Raised by [State graph descriptions](#state-graph-descriptions), as its section explains. |
| `The state "<name>" must be an object with a "clip" or the "points" of a blend space.` | Raised by [State graph descriptions](#state-graph-descriptions), as its section explains. |
| `The state "<name>" has the unknown key "<key>".` | Raised by [State graph descriptions](#state-graph-descriptions), as its section explains. |
| `The state "<name>" plays a "clip" or the "points" of a blend space, one of the two.` | Raised by [State graph descriptions](#state-graph-descriptions), as its section explains. |
| `The blend space of the state "<name>" needs "by", the name of a vector parameter.` | Raised by [State graph descriptions](#state-graph-descriptions), as its section explains. |
| `The blend space of the state "<name>" needs a list of two points or more in "points".` | Raised by [State graph descriptions](#state-graph-descriptions), as its section explains. |
| `The point <n> of the state "<name>" needs a "clip" and "at", a vector of two numbers that points away from zero, since a blend space picks its points by their directions.` | Raised by [State graph descriptions](#state-graph-descriptions), as its section explains. |
| `The initial state "<name>" does not exist.` | Raised by [State graph descriptions](#state-graph-descriptions), as its section explains. |
| `The transition <n> must be an object with "from" and "to".` | Raised by [State graph descriptions](#state-graph-descriptions), as its section explains. |
| `The transition <n> has the unknown key "<key>".` | Raised by [State graph descriptions](#state-graph-descriptions), as its section explains. |
| `The transition <n> starts from the unknown state "<name>".` | Raised by [State graph descriptions](#state-graph-descriptions), as its section explains. |
| `The transition <n> goes to the unknown state "<name>".` | Raised by [State graph descriptions](#state-graph-descriptions), as its section explains. |
| `The transition <n> needs an exit time and a fade of at least 0.` | Raised by [State graph descriptions](#state-graph-descriptions), as its section explains. |
| `The condition "<text>" of the transition <n> <problem>.` | Raised by [State graph descriptions](#state-graph-descriptions), as its section explains. |
| `A state graph plays on a sprite animator, an animated batch, a 2D animator or a 3D animator.` | Raised by `graph:newPlayer`, as its section explains. |
| `The state graph plays the clip "<name>", which its target lacks.` | Raised by `graph:newPlayer`, as its section explains. |
| `The state graph has no parameter "<name>".` | Raised by `player:set` and `player:get`, as their sections explain. |
| `The parameter "<name>" is a <kind>, not a trigger.` | Raised by `player:trigger`, as its section explains. |
| `The state graph has no state "<name>".` | Raised by `player:enter`, as its section explains. |
| `The state graph player has no event "<event>". Its events are "stateChanged" and "update".` | Raised by `player:on`, as its section explains. |
