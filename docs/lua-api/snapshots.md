# 📖 `haylen.snapshots`

The module `haylen.snapshots` saves the state of a simulation by the number of its step, takes it back and compares it with another machine. A network model builds on it: it saves the state before each step, restores the state of a step when a late command changes it, plays the steps from there again and compares the hash of a step with the hash that another player sent, so a desync names the parts that differ. The state belongs to parts, each with a name: a plain table of the game that the module saves itself, or a table of methods that saves a state of its own, such as a physics world. The steps that play again hold every sound that starts in them. This page lists every function, the event `resimulationChanged` and every error. The [multiplayer guide](../network/multiplayer.md#rollback) shows a whole match that rolls back, and the [network architecture guide](../network/architecture.md#the-pieces-of-a-network-model) explains the pieces.

```lua
local snapshots = require('haylen.snapshots')
```

An ordinary game uses the functions of the module, which work on the snapshots of the app, since a machine runs one simulation. An app that runs several simulations at once, such as a test that plays both players of a match or a bot that tries its moves ahead, makes a [`Snapshots`](#snapshots) object for each one with [`snapshots.newSnapshots`](#snapshotsnewsnapshotsoptions).

## Functions

### snapshots.addTable(name, state, options)

Adds the plain table `state` as a part named `name` and returns a [`Connection`](signal.md#connection), whose `disconnect` removes the part. A save copies the values of the table into a buffer of the step, and a restore writes them back into the same tables, so the code that holds one of those tables keeps it. A state holds booleans, numbers, strings, plain tables and the `Vec2`, `Vec3`, `Vec4`, `Quat` and `Color` values of [`haylen.math`](math.md), with booleans, numbers and strings as keys. A function, a userdata of another type, a table with a metatable or one table at two places raises an error at the save, since a restore cannot make it again. The hash of the part follows the keys in a fixed order, so two machines with the same values reach the same hash whatever order their tables received their keys in.

The table `options` is optional and takes `owner`, which removes the part when the owner ends, as [owners](events.md#owners) describe. Add every part before the first step that the snapshots save, since a restore refuses a step that a part holds no state of.

```lua
local snapshots = require('haylen.snapshots')
local math = require('haylen.math')

local game = {score = 0, ball = math.vec2(0, 0), players = {{x = 10}, {x = 90}}}
snapshots.addTable('game', game)

snapshots.save(0)
game.score = 3
snapshots.restore(0)
print(game.score) -- 0
```

### snapshots.add(name, part, options)

Adds `part` as a part named `name` and returns a [`Connection`](signal.md#connection). The part is either an object of the engine that keeps its own states, such as the [`TimerScheduler`](timer.md#timerscheduler), the [`TweenScheduler`](tween.md#tweenscheduler) and the [`Random`](math.md#random) of a simulation, a [`PhysicsWorld2D`](physics2d.md#physicsworld2d) of 2D physics, a [`PhysicsWorld3D`](physics3d.md#physicsworld3d), an [`Animator2D`](animation2d.md#animator2d), an [`Animator3D`](animation3d.md#animator3d), a [`NodeTree2D`](nodes2d.md#nodetree2d) or a [`NodeTree3D`](nodes3d.md#nodetree3d), which the part holds while it lives, or a table that keeps its own states, so it can save what lives outside Lua. Such a table holds these methods.

| Method | Meaning |
| --- | --- |
| `part:save(step)` | Keeps the state of the step and returns its hash, an integer. |
| `part:restore(step)` | Takes back the state that `save` kept for the step. |
| `part:discard(before)` | Optional. Forgets the states of the steps before `before`. |

The table `options` takes `owner`, as in [`snapshots.addTable`](#snapshotsaddtablename-state-options). An error of `save` or `restore` reaches the caller of `snapshots.save` or `snapshots.restore`, and an error of `discard` reaches the error screen.

```lua
local snapshots = require('haylen.snapshots')

local world = {value = 1, kept = {}}

function world:save(step)
    self.kept[step] = self.value
    return self.value
end

function world:restore(step)
    self.value = self.kept[step]
end

function world:discard(before)
    for step in pairs(self.kept) do
        if step < before then
            self.kept[step] = nil
        end
    end
end

snapshots.add('world', world)
```

### snapshots.save(step)

Saves every part in the step `step`, an integer from `0`, and returns the hash of the step, which joins the hashes of the parts in the order of their names. Save the state before the step runs, so a restore of the step plays it from its start. A second save of a step replaces it. The snapshots keep at most 1024 steps, so discard the steps that no restore needs.

```lua
local hash = snapshots.save(step)
```

### snapshots.restore(step)

Takes back the state of every part in the step `step`. A step that was never saved or that was discarded raises an error, and so does a part added after the step, before any part restores.

```lua
snapshots.restore(mismatch)
```

### snapshots.discard(before)

Forgets the steps before `before` in every part, such as the steps that every player confirmed.

```lua
snapshots.discard(commands.unconfirmedStep)
```

### snapshots.hasStep(step)

Returns whether the snapshots keep the step `step`.

```lua
print(snapshots.hasStep(12))
```

### snapshots.hash(step)

Returns the hash of the step `step`, an integer that may be negative, since it holds the 64 bits of the hash.

```lua
peer:send(server, net.encodeMessagePack({step = step, hash = snapshots.hash(step)}))
```

### snapshots.hashes(step)

Returns the hash of every part in the step `step` as a list of tables `{name, hash}` in the order of the names. Send it to another player to compare a step part by part.

```lua
local parts = snapshots.hashes(step)
print(parts[1].name, parts[1].hash)
```

### snapshots.compare(step, hashes)

Compares the step `step` with the list `hashes` of another machine, in the form that `snapshots.hashes` returns, and returns `nil` when every part agrees. Otherwise it returns the report of the desync, a table with these fields.

| Field | Type | Meaning |
| --- | --- | --- |
| `step` | integer | The step that differs. |
| `parts` | table | A list of the parts that differ, each a table with `name`, the `hash` of this machine and the `remoteHash` of the other, where a side without a part of the name has no field. |

```lua
local report = snapshots.compare(message.step, message.hashes)
if report then
    for _, part in ipairs(report.parts) do
        print('The part ' .. part.name .. ' differs at the step ' .. report.step .. '.')
    end
end
```

### snapshots.newSnapshots(options)

Makes a [`Snapshots`](#snapshots) object, which keeps the parts and the steps of one more simulation apart from those of the app. The table `options` is optional and takes `owner`, whose end removes every part and forgets every step.

```lua
local snapshots = require('haylen.snapshots')

local left, right = {x = 0}, {x = 0}
local leftStates, rightStates = snapshots.newSnapshots(), snapshots.newSnapshots()
leftStates:addTable('game', left)
rightStates:addTable('game', right)
print(leftStates:save(0) == rightStates:save(0)) -- true
```

### snapshots.setResimulating(value)

Tells the engine whether the steps that run now play again after a restore. While the value is `true`, [`audio.play`](audio.md#audioplaysound-options) starts no sound and returns a voice that already finished, since the sound played the first time the step ran, and plugins with other effects that cannot be taken back, such as particles, hold them the same way through the event `resimulationChanged`. Set it back to `false` before the step that runs for the first time.

```lua
snapshots.restore(mismatch)
snapshots.setResimulating(true)
for again = mismatch, step - 1 do
    model:run(again)
end
snapshots.setResimulating(false)
```

### snapshots.resimulating()

Returns whether the steps that run now play again.

```lua
if not snapshots.resimulating() then
    effects:burst(position)
end
```

### snapshots.setSimulating(value)

Tells the engine whether the code that runs now is a step of the simulation, the code that every player runs to the same state. In development, the [determinism check](../network/architecture.md#deterministic-lua) warns once for each file and line of such a step that reads what differs between machines, such as the clock of the system. Set it to `true` before the step runs and back to `false` after it.

```lua
snapshots.setSimulating(true)
model:run(step)
snapshots.setSimulating(false)
```

### snapshots.simulating()

Returns whether the code that runs now is a step of the simulation.

```lua
print(snapshots.simulating())
```

## Snapshots

A `Snapshots`, named `haylen.Snapshots` in messages, holds the parts and the steps of one simulation that [`snapshots.newSnapshots`](#snapshotsnewsnapshotsoptions) made. Its methods do what the functions of the module with the same names do, on its own parts and steps. A part that names no `owner` belongs to the object, so it ends once nothing holds the object. The marks [`snapshots.setSimulating`](#snapshotssetsimulatingvalue) and [`snapshots.setResimulating`](#snapshotssetresimulatingvalue) stay functions of the module, since they tell the engine about the code that runs now, whichever simulation it belongs to.

| Method | Does the same as |
| --- | --- |
| `states:add(name, part, options)` | [`snapshots.add`](#snapshotsaddname-part-options) |
| `states:addTable(name, state, options)` | [`snapshots.addTable`](#snapshotsaddtablename-state-options) |
| `states:save(step)` | [`snapshots.save`](#snapshotssavestep) |
| `states:restore(step)` | [`snapshots.restore`](#snapshotsrestorestep) |
| `states:discard(before)` | [`snapshots.discard`](#snapshotsdiscardbefore) |
| `states:hasStep(step)` | [`snapshots.hasStep`](#snapshotshasstepstep) |
| `states:hash(step)` | [`snapshots.hash`](#snapshotshashstep) |
| `states:hashes(step)` | [`snapshots.hashes`](#snapshotshashesstep) |
| `states:compare(step, hashes)` | [`snapshots.compare`](#snapshotscomparestep-hashes) |

```lua
local states = snapshots.newSnapshots({owner = self})
states:addTable('field', self.field)
states:save(step)
states:restore(step)
```

## Events

### resimulationChanged

The engine publishes `resimulationChanged` on [`haylen.events`](events.md) when `snapshots.setResimulating` changes the value. Its table holds `resimulating`, a boolean.

```lua
local events = require('haylen.events')

events.on('resimulationChanged', function(change)
    print('Playing steps again: ' .. tostring(change.resimulating) .. '.')
end)
```

## Errors

| Message | Cause |
| --- | --- |
| `A part of the snapshots needs a name, which the report of a desync shows.` | The name of `snapshots.add` or `snapshots.addTable` is empty. |
| `The snapshots already hold a part named "<name>". Give each part a name of its own.` | Another part has the name. |
| `The part "<name>" of the snapshots needs the methods "save" and "restore", and "discard" when it keeps states to forget.` | The table of `snapshots.add` lacks `save` or `restore`, or one of its methods is not a function. |
| `The snapshots keep at most 1024 steps. Discard the steps that no restore needs, such as the ones that every player confirmed.` | The function `snapshots.save` got a new step while the snapshots keep 1024. |
| `The snapshots keep no state of the step <step>. Save the step first, and discard only the steps that no restore needs.` | The functions `snapshots.restore`, `snapshots.hash`, `snapshots.hashes` or `snapshots.compare` named a step that was never saved or that was discarded. |
| `The part "<name>" of the snapshots was added after the step <step>, so it holds no state of it. Add every part before the first step that the snapshots save.` | The function `snapshots.restore` named a step that a part holds no state of. |
| `The state "<name>" of the snapshots holds a value of the type <type> at "<path>". A state holds booleans, numbers, strings, plain tables and the "Vec2", "Vec3", "Vec4", "Quat" and "Color" values of the math module.` | A table of `snapshots.addTable`, or the `data` table of a node of a tree of `snapshots.add`, holds a value that a restore cannot make again, such as a function. The path of a `data` table starts with the key of its node. |
| `The state "<name>" of the snapshots has a key of the type <type> in "<path>". A state takes booleans, numbers and strings as keys.` | A table of the state has a key of another type. |
| `The state "<name>" of the snapshots holds a table with a metatable at "<path>". A state holds plain tables, which a restore can make again.` | A table of the state has a metatable. |
| `The state "<name>" of the snapshots holds one table at two places, which a restore would split in two. Keep each table of a state at one place.` | The state holds the same table under two keys. |
| `The state "<name>" of the snapshots nests its tables deeper than 32 levels at "<path>", or holds a table inside itself.` | The tables of the state nest too deep or form a cycle. |
| `The state "<name>" of the snapshots keeps at most 1024 steps. Discard the steps that no restore needs.` | A state of `snapshots.addTable` got a new step while it keeps 1024. |
| `The state "<name>" of the snapshots keeps nothing of the step <step>.` | A state of `snapshots.addTable` holds no copy of the step that a restore asked for. |
| `bad argument #2 to 'add' (a table of methods or an object that keeps its own states expected, got <type>)` | The part of `snapshots.add` is a userdata of a type that keeps no states, such as a `Timer`. |
| `bad argument #<n> to '<function>' (<type> expected, got <type>)` | An argument has the wrong type, such as a name that is not a string, a part that is not a table or a step that is not an integer. |
| `The method "save" of the part "<name>" of the snapshots returns the hash of the state of the step as an integer.` | The method `save` of a part of `snapshots.add` returned another value. |
