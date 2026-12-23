# 📜 Plugin contract

This page lists every service, interface, enum and struct of the plugin contract, which the command `haylen engine contract` writes from the description in `engine/contract/`. The [guide of the contract](../tools/contract.md) explains the description, the boundary and the layers that the tooling generates.

The engine follows version 281 of the contract.

## The context ai

The decisions of the agents of an app, which the built-in plugin `haylen.ai` provides: influence maps that agents read to choose where to go, and perceptions that remember what the senses of an agent found, which plugins of every language make and drive by their handles, such as a sense of a plugin that reports what an agent hears.

The Lua modules that bind the context through its clients, whose names follow the verbs of the Lua API: `haylen.ai`.

#### The enum `Falloff` of ai

How a stamp of an influence map weakens from its center to its radius.

| Value | Description |
| --- | --- |
| `constant` | Keeps the whole strength up to the radius. |
| `linear` | Weakens in a straight line to nothing at the radius. |
| `quadratic` | Weakens with the square of the distance to nothing at the radius. |

#### The enum `Sense` of ai

The sense that perceived a target.

| Value | Description |
| --- | --- |
| `sight` | Sight, which keeps a target sensed while it stays in view. |
| `hearing` | Hearing, of a sound at a place. |
| `touch` | Touch, such as a hit. |

#### The enum `PerceptionChange` of ai

What changed for a target of a perception.

| Value | Description |
| --- | --- |
| `perceived` | The target is new, came back into view or made a sound or a touch. |
| `lost` | The target left the view and stays remembered where it was last seen. |
| `forgotten` | The target went unsensed for longer than the perception remembers. |

#### The enum `BehaviorStatus` of ai

What a node of a behavior tree answers when it ticks.

| Value | Description |
| --- | --- |
| `success` | The node did what it does. |
| `failure` | The node could not do what it does. |
| `running` | The node goes on at the next tick. |

### `haylen.ai.BehaviorNode`

An interface. A kind of node of behavior trees that a plugin adds by name, such as an attack or a patrol, which the trees of every language name in their descriptions with options of their own. Each node of the kind in a tree keeps a block of memory that the tree holds, so the plugin keeps the progress of every node without objects of its own. The C++ layer calls it through `ai::BehaviorNodeClient` and implements it through `ai::BehaviorNodeProvider`.

In Lua: Scripts write the leaves of their trees as functions of the description, which run in the Lua state, so a kind of node that trees find by name is a part of plugins of native code, which scripts name with `ai.node`.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `getMemorySize()` | `u32` | `frame` | `failed` | Tells how many bytes of memory each node of the kind keeps in its tree. |
| `tick(step: struct<Step>)` | `enum<BehaviorStatus>` | `frame` | `failed`, `unsupported` | Ticks one node of the kind. |

#### The struct `BehaviorNode.Step` of ai

One tick of one node of the kind, which stays valid for the call alone.

| Field | Type | Description |
| --- | --- | --- |
| `node` | `u64` | The key of the node, which `haylen.ai.BehaviorTrees` takes while the node ticks to tick its children and to read and write the blackboard of its tree. |
| `options` | `variant` | The options that the description of the node gives it, or null. |
| `memory` | `view` | The memory of the node, as many bytes as `getMemorySize` asked for, which holds zeros when the tree starts and after every reset of the node. |
| `childCount` | `u32` | How many children the node has. |
| `deltaSeconds` | `f32` | The seconds of the tick. |

### `haylen.ai.CurveShape`

An interface. A shape of response curves that a plugin adds by name, such as a curve of steps or of a table of points, which the considerations of utility selectors name next to the shapes of the engine. The selector clamps the input and the result to the range from 0 to 1. The C++ layer calls it through `ai::CurveShapeClient` and implements it through `ai::CurveShapeProvider`.

In Lua: A selector evaluates the curve of every consideration of every option in every choice, which a call across the Lua boundary would make many calls of every frame, so scripts name the shapes of plugins in their considerations.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `evaluate(input: f32, curve: struct<Curve>)` | `f32` | `frame` | `failed`, `unsupported` | Turns an input into a utility. |

#### The struct `CurveShape.Curve` of ai

The numbers of a curve, which each shape reads as it needs.

| Field | Type | Description |
| --- | --- | --- |
| `slope` | `f32` | The slope of the curve, 1 by default. |
| `exponent` | `f32` | The exponent of the curve, 1 by default. |
| `shift` | `f32` | How far the curve moves along the input, 0 by default. |
| `offset` | `f32` | How far the curve moves along the result, 0 by default. |

### `haylen.ai.MachineState`

An interface. A state of a state machine of `haylen.ai.StateMachines`, which the machine enters, updates while it is the current state and exits. The C++ layer calls it through `ai::MachineStateClient` and implements it through `ai::MachineStateProvider`.

In Lua: Scripts make their state machines with `ai.newStateMachine`, whose states are tables of functions.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `enter()` | Nothing | `frame` | `failed` | Runs when the machine enters the state. |
| `update(deltaSeconds: f32)` | Nothing | `frame` | `failed` | Runs at every update of the machine while the state is current. |
| `exit()` | Nothing | `frame` | `failed` | Runs when the machine leaves the state. |

### `haylen.ai.InfluenceMaps`

A singleton service. The influence maps of plugins, grids of influence over the world, such as the threat of enemies or the pull of resources, each kept until it is released or its owner ends. The cell of the column `c` and the row `r` covers the square from `origin + (c, r) * cellSize`. The C++ layer calls it through `ai::InfluenceMapsClient` and implements it through `ai::InfluenceMapsProvider`.

In Lua: the module `haylen.ai` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `create(owner: owner, options: struct<Options>)` | `handle<InfluenceMap>` | `frame` | `invalid`, `unsupported` | Makes a map whose cells hold 0, kept until it is released or the owner ends. |
| `release(map: handle<InfluenceMap>)` | Nothing | `frame` | `stale` | Lets go of a map. |
| `getCell(map: handle<InfluenceMap>, column: i32, row: i32)` | `f32` | `frame` | `invalid`, `stale` | Returns the value of a cell. |
| `setCell(map: handle<InfluenceMap>, column: i32, row: i32, value: f32)` | Nothing | `frame` | `invalid`, `stale` | Changes the value of a cell. |
| `sample(map: handle<InfluenceMap>, position: vec2)` | `f32` | `frame` | `stale` | Returns the value at a position of the world, interpolated between the centers of the cells, and 0 outside the map. |
| `stamp(map: handle<InfluenceMap>, center: vec2, strength: f32, radius: f32, falloff: enum<Falloff>)` | Nothing | `frame` | `stale` | Adds a strength to the cells whose centers lie within a radius of a point, weakened by the distance. |
| `propagate(map: handle<InfluenceMap>, decay: f32, momentum: f32)` | Nothing | `frame` | `stale` | Spreads the influence once: every cell moves toward the strongest influence of its eight neighbors, reduced by `e ^ (-decay * distance in cells)`. |
| `scale(map: handle<InfluenceMap>, factor: f32)` | Nothing | `frame` | `stale` | Multiplies every cell by a factor, such as a fade of old influence every frame. |
| `fill(map: handle<InfluenceMap>, value: f32)` | Nothing | `frame` | `stale` | Gives every cell one value. |
| `findHighest(map: handle<InfluenceMap>, center: vec2, radius: f32)` | `struct<Spot>` | `frame` | `stale` | Returns the cell of the highest value whose center lies within a radius of a point. |
| `findLowest(map: handle<InfluenceMap>, center: vec2, radius: f32)` | `struct<Spot>` | `frame` | `stale` | Returns the cell of the lowest value whose center lies within a radius of a point. |

#### The struct `InfluenceMaps.Options` of ai

The grid of a map.

| Field | Type | Description |
| --- | --- | --- |
| `columns` | `i32` | The columns of the map, at least 1. |
| `rows` | `i32` | The rows of the map, at least 1. |
| `cellSize` | `f32` | The side of a cell in units of the world, above 0. |
| `origin` | `vec2` | The corner of the first cell in the world. |

#### The struct `InfluenceMaps.Spot` of ai

The value of a cell at its center.

| Field | Type | Description |
| --- | --- | --- |
| `found` | `bool` | Whether a cell lies in the circle that the search covers. |
| `position` | `vec2` | The center of the cell. |
| `value` | `f32` | The value of the cell. |

### `haylen.ai.Perceptions`

A singleton service. The perceptions of the agents of plugins, each kept until it is released or its owner ends. Each one remembers a record for each target that its senses perceived and forgets a target once it goes unsensed for `forgetAfter` seconds, and each update turns what happened since the update before into events in a fixed order. The C++ layer calls it through `ai::PerceptionsClient` and implements it through `ai::PerceptionsProvider`.

In Lua: the module `haylen.ai` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `create(owner: owner, options: struct<Options>)` | `handle<Perception>` | `frame` | `invalid`, `unsupported` | Makes a perception that knows no target, kept until it is released or the owner ends. |
| `release(perception: handle<Perception>)` | Nothing | `frame` | `stale` | Lets go of a perception. |
| `report(perception: handle<Perception>, stimulus: struct<Stimulus>)` | Nothing | `frame` | `invalid`, `stale`, `unsupported` | Hands a perception a stimulus at its time, which the next update turns into events. |
| `update(perception: handle<Perception>, seconds: f32, events: sink<Event>)` | Nothing | `frame` | `invalid`, `stale` | Advances the clock of a perception, loses the targets that sight did not see since the update before, forgets the records sensed too long ago and writes the events of the changes in the order they happened. |
| `getRecords(perception: handle<Perception>, records: sink<Record>)` | Nothing | `frame` | `stale` | Writes the records of the targets that a perception knows, in the order they were first perceived. |
| `forget(perception: handle<Perception>, target: u64)` | `bool` | `frame` | `stale` | Forgets a target at once, which the next update reports, and returns whether the perception knew it. |

#### The struct `Perceptions.Options` of ai

How a perception remembers.

| Field | Type | Description |
| --- | --- | --- |
| `forgetAfter` | `f32` | The seconds after which a target that no sense perceives is forgotten. |
| `maxRecords` | `u32` | The most targets that the perception holds, from 1 to 4096, which forgets the one sensed longest ago to make room for a new one. |

#### The struct `Perceptions.Stimulus` of ai

What a sense found.

| Field | Type | Description |
| --- | --- | --- |
| `target` | `u64` | The target, by a number that its sense gives it, such as the id of a body. |
| `sense` | `enum<Sense>` | The sense. |
| `team` | `u64` | The team of the target, such as the category of a body. |
| `position` | `vec3` | Where the target was, with 0 for `z` in 2D. |
| `strength` | `f32` | How strong the stimulus was, from 0 to 1. |

#### The struct `Perceptions.Record` of ai

What a perception knows of a target.

| Field | Type | Description |
| --- | --- | --- |
| `target` | `u64` | The target. |
| `sense` | `enum<Sense>` | The sense of the last stimulus. |
| `team` | `u64` | The team of the target. |
| `position` | `vec3` | Where the target was at the last stimulus. |
| `strength` | `f32` | How strong the last stimulus was. |
| `time` | `f32` | The time of the perception when the last stimulus came. |
| `sensed` | `bool` | Whether sight sees the target right now. |

#### The struct `Perceptions.Event` of ai

A change of a target in the last update, with its record as it was.

| Field | Type | Description |
| --- | --- | --- |
| `change` | `enum<PerceptionChange>` | What changed. |
| `record` | `struct<Record>` | The record of the target. |

### `haylen.ai.BehaviorNodes`

A registry service. The kinds of nodes of behavior trees that plugins add by name, which the descriptions of trees name as the kind of a node. The C++ layer calls it through `ai::BehaviorNodesClient` and implements it through `ai::BehaviorNodesProvider`.

In Lua: the module `haylen.ai` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `add(name: string, entry: object<BehaviorNode>, owner: owner)` | `handle<BehaviorNode>` | `frame` | `invalid`, `stale` | Adds a kind of behavior node under a name until its owner ends or it is removed. |
| `remove(entry: handle<BehaviorNode>)` | Nothing | `frame` | `stale` | Removes a kind of behavior node, and a tree that still holds a node of the kind fails at its next tick with a sentence that names the kind. |
| `find(name: string)` | `object<BehaviorNode>` | `frame` | `notFound` | Finds a kind of behavior node by its name. |

### `haylen.ai.CurveShapes`

A registry service. The shapes of response curves that plugins add by name, which the considerations of utility selectors name as their shape. The C++ layer calls it through `ai::CurveShapesClient` and implements it through `ai::CurveShapesProvider`.

In Lua: the module `haylen.ai` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `add(name: string, entry: object<CurveShape>, owner: owner)` | `handle<CurveShape>` | `frame` | `invalid`, `stale` | Adds a shape of response curves under a name until its owner ends or it is removed. |
| `remove(entry: handle<CurveShape>)` | Nothing | `frame` | `stale` | Removes a shape of response curves, and a selector that still scores with it fails at its next score with a sentence that names the shape. |
| `find(name: string)` | `object<CurveShape>` | `frame` | `notFound` | Finds a shape of response curves by its name. |

### `haylen.ai.BehaviorTrees`

A singleton service. The behavior trees that plugins make from descriptions and tick by their handles, and the functions that a node of a plugin calls while it ticks to tick its children and to share the values of the blackboard of its tree. The C++ layer calls it through `ai::BehaviorTreesClient` and implements it through `ai::BehaviorTreesProvider`.

In Lua: the module `haylen.ai` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `create(owner: owner, options: struct<Options>)` | `handle<BehaviorTree>` | `frame` | `invalid`, `unsupported` | Makes a tree from a description, kept until it is released or the owner ends. A description is a map with the `kind` of the node, which names a composite, a decorator or `wait` of the engine or a kind of node of `haylen.ai.BehaviorNodes`, its `children` as a list of descriptions, its `count` and `seconds` where its kind takes them, and the `options` that a kind of a plugin reads. |
| `release(tree: handle<BehaviorTree>)` | Nothing | `frame` | `stale` | Lets go of a tree. |
| `tick(tree: handle<BehaviorTree>, deltaSeconds: f32)` | `enum<BehaviorStatus>` | `frame` | `stale`, `failed` | Ticks the root of a tree, which returns to its first child after it finishes. |
| `reset(tree: handle<BehaviorTree>)` | Nothing | `frame` | `stale`, `failed` | Forgets the running children, counters, timers and the memory of the nodes of a tree, keeping its blackboard. |
| `getValue(tree: handle<BehaviorTree>, key: string)` | `variant` | `frame` | `stale`, `notFound` | Reads a value of the blackboard of a tree. |
| `setValue(tree: handle<BehaviorTree>, key: string, value: variant)` | Nothing | `frame` | `stale` | Writes a value of the blackboard of a tree. |
| `tickChild(node: u64, index: u32, deltaSeconds: f32)` | `enum<BehaviorStatus>` | `frame` | `invalid`, `failed` | Ticks a child of a node of a plugin while the node ticks. |
| `resetChild(node: u64, index: u32)` | Nothing | `frame` | `invalid`, `failed` | Forgets the progress of a child of a node of a plugin while the node ticks, such as a child that the node stops running. |
| `getNodeValue(node: u64, key: string)` | `variant` | `frame` | `invalid`, `notFound` | Reads a value of the blackboard of the tree of a node of a plugin while the node ticks. |
| `setNodeValue(node: u64, key: string, value: variant)` | Nothing | `frame` | `invalid` | Writes a value of the blackboard of the tree of a node of a plugin while the node ticks. |

#### The struct `BehaviorTrees.Options` of ai

The description of a tree and the values that its blackboard starts with.

| Field | Type | Description |
| --- | --- | --- |
| `description` | `variant` | The description of the root of the tree. |
| `blackboard` | `variant` | A map of the values that the blackboard starts with, or null for an empty blackboard. |

### `haylen.ai.StateMachines`

A singleton service. The state machines that plugins make and drive by their handles, which run one named state at a time. The C++ layer calls it through `ai::StateMachinesClient` and implements it through `ai::StateMachinesProvider`.

In Lua: the module `haylen.ai` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `create(owner: owner, options: struct<Options>)` | `handle<StateMachine>` | `frame` | `unsupported` | Makes a machine without states, kept until it is released or the owner ends. |
| `release(machine: handle<StateMachine>)` | Nothing | `frame` | `stale` | Lets go of a machine. |
| `addState(machine: handle<StateMachine>, name: string, state: object<MachineState>)` | Nothing | `frame` | `invalid`, `stale` | Adds a state to a machine, which stays while the machine lives. |
| `change(machine: handle<StateMachine>, name: string)` | Nothing | `frame` | `invalid`, `stale`, `failed` | Leaves the current state and enters the state of the name, after the change that runs, in the order of the requests. |
| `update(machine: handle<StateMachine>, deltaSeconds: f32)` | Nothing | `frame` | `stale`, `failed` | Updates the current state of a machine. |
| `getCurrent(machine: handle<StateMachine>)` | `string` | `frame` | `stale` | Tells the current state of a machine, which is empty until its first change. |
| `getPrevious(machine: handle<StateMachine>)` | `string` | `frame` | `stale` | Tells the state that a machine left last, which is empty until its second change. |
| `getElapsed(machine: handle<StateMachine>)` | `f32` | `frame` | `stale` | Tells the seconds that a machine spent in its current state. |

#### The struct `StateMachines.Options` of ai

How a machine starts.

| Field | Type | Description |
| --- | --- | --- |
| `initial` | `string` | The state that the machine enters at its first update when no change came before it, or empty for a machine that waits for its first change. |

### `haylen.ai.UtilitySelectors`

A singleton service. The utility selectors that plugins make and drive by their handles, which score each option by the product of its considerations and choose the best one. The plugin sets the input of each consideration before it scores. The C++ layer calls it through `ai::UtilitySelectorsClient` and implements it through `ai::UtilitySelectorsProvider`.

In Lua: the module `haylen.ai` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `create(owner: owner, options: struct<Options>)` | `handle<UtilitySelector>` | `frame` | `invalid`, `unsupported` | Makes a selector without options, kept until it is released or the owner ends. |
| `release(selector: handle<UtilitySelector>)` | Nothing | `frame` | `stale` | Lets go of a selector. |
| `addOption(selector: handle<UtilitySelector>, name: string, weight: f32)` | `u32` | `frame` | `invalid`, `stale` | Adds an option to a selector. |
| `addConsideration(selector: handle<UtilitySelector>, option: u32, consideration: struct<Consideration>)` | `u32` | `frame` | `invalid`, `stale`, `notFound`, `unsupported` | Adds a consideration to an option of a selector, whose input is 0 until the plugin sets it. |
| `setInput(selector: handle<UtilitySelector>, option: u32, consideration: u32, value: f32)` | Nothing | `frame` | `invalid`, `stale` | Sets the input of a consideration, which the next score reads. |
| `score(selector: handle<UtilitySelector>, option: u32)` | `f32` | `frame` | `invalid`, `stale`, `failed` | Scores an option by its considerations and its weight. |
| `choose(selector: handle<UtilitySelector>)` | `struct<Choice>` | `frame` | `stale`, `failed` | Chooses an option by the tolerance of the selector, where earlier options win ties of the best score. |

#### The struct `UtilitySelectors.Options` of ai

How a selector chooses.

| Field | Type | Description |
| --- | --- | --- |
| `tolerance` | `f32` | With 0 the selector chooses the best option, and above 0 up to 1 it chooses at random, weighted by score, among the options that score at least `tolerance` times the best score, which makes agents less predictable. |
| `seed` | `u64` | The seed of the random choices, so a selector chooses the same way on every machine. |

#### The struct `UtilitySelectors.Consideration` of ai

A consideration of an option, whose input runs from `minimum` to `maximum` before its curve.

| Field | Type | Description |
| --- | --- | --- |
| `name` | `string` | The name of the consideration, such as `distance`. |
| `minimum` | `f32` | The input that maps to 0. |
| `maximum` | `f32` | The input that maps to 1, which differs from the minimum. |
| `shape` | `string` | The shape of the curve, `linear`, `polynomial`, `logistic`, `logit` or `normal`, or the name of a shape of `haylen.ai.CurveShapes`. |
| `curve` | `struct<CurveShape.Curve>` | The numbers of the curve. |

#### The struct `UtilitySelectors.Choice` of ai

The option that a selector chose.

| Field | Type | Description |
| --- | --- | --- |
| `found` | `bool` | Whether an option scored above 0. |
| `option` | `u32` | The index of the option. |
| `score` | `f32` | The score of the option. |

## The context animation

The animation that both dimensions share, which the built-in plugin `haylen.animation` provides, with the tracks and the blend nodes that plugins add by name: a track carries a value of the plugin in the clips of characters, such as a parameter of a material, and a blend node sets the weights of the layers of an animator from a parameter that the app moves, such as the speed and the direction of a walk.

The Lua modules that bind the context through its clients, whose names follow the verbs of the Lua API: `haylen.animation`.

### `haylen.animation.Track`

An interface. A track that a plugin adds by name, whose keys the clips of characters carry for the targets that the plugin reads, such as the glow of an aura or the volume of a sound. An animator hands the track the value of each of its targets once in every update, mixed from its clips, its layers and its crossfades and blended toward the rest of the target where they leave it unkeyed, as the engine mixes the bones toward their bind pose. The C++ layer calls it through `animation::TrackClient` and implements it through `animation::TrackProvider`.

In Lua: Every animator hands its tracks their values in every update, which a call across the Lua boundary would make a call for each animator and each target of every frame, so scripts name the tracks of plugins in the clips of their characters.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `apply(sample: struct<Sample>)` | Nothing | `frame` | `failed`, `unsupported` | Applies the value of a target of the track for one update of an animator. |
| `getRest(tree: u64, node: u64, target: string)` | `vec4` | `frame` | `failed`, `unsupported` | Returns the rest of a target for an animator, the value that the target had before any clip moved it, such as the color that a material has of its own, which the animator blends toward where its clips leave the target unkeyed and applies once no clip keys it. An animator asks it once, when a clip that keys the target starts to play. |

#### The struct `Track.Sample` of animation

The value of one target of the track that an animator reached in an update, which stays valid for the call alone.

| Field | Type | Description |
| --- | --- | --- |
| `tree` | `u64` | The key of the tree of the node, which no other tree of the process shares. |
| `node` | `u64` | The key of the node of the animator in its tree, which with the key of the tree tells the characters that play the track apart. |
| `target` | `string` | The target of the track that the clips key, such as `aura`. |
| `value` | `vec4` | The value of the target, whose four numbers the plugin reads as it needs, which blends toward the rest of the target that `getRest` returns where a clip, a layer or a crossfade leaves it unkeyed. |

### `haylen.animation.BlendNode`

An interface. A blend node that a plugin adds by name, which an animator asks in every update for the weights of the layers that it blends, from the parameter that the app moves, such as a blend of walking and running by the speed of a character. The C++ layer calls it through `animation::BlendNodeClient` and implements it through `animation::BlendNodeProvider`.

In Lua: Every animator that blends asks its blend node in every update, which a call across the Lua boundary would make a call for each animator of every frame, so scripts name the blend nodes of plugins on their animators.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `evaluate(step: struct<Step>)` | Nothing | `frame` | `failed`, `unsupported` | Sets the weights of the layers of an animator for one update. |

#### The struct `BlendNode.Step` of animation

The layers of one animator in one update, with the view of their weights that the blend node writes, which stays valid for the call alone.

| Field | Type | Description |
| --- | --- | --- |
| `tree` | `u64` | The key of the tree of the node, which no other tree of the process shares. |
| `node` | `u64` | The key of the node of the animator in its tree. |
| `parameter` | `vec2` | The parameter of the blend that the app moves, such as the speed in its first number, or a direction in both. |
| `deltaSeconds` | `f32` | The seconds of the update. |
| `count` | `u32` | How many layers the animator blends, which is how many weights the blend node writes. |
| `weights` | `view` | The weights of the layers in the order that the animator names them, a 32-bit float each, which the blend node sets from 0 to 1. |

### `haylen.animation.Tracks`

A registry service. The tracks that plugins add by name, which the clips of characters key under the name of the track. The C++ layer calls it through `animation::TracksClient` and implements it through `animation::TracksProvider`.

In Lua: the module `haylen.animation` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `add(name: string, track: object<Track>, owner: owner)` | `handle<Track>` | `frame` | `invalid`, `stale` | Adds a track under a name until its owner ends or it is removed. |
| `remove(track: handle<Track>)` | Nothing | `frame` | `stale` | Removes a track, and an animator that still plays it fails at its next update with a sentence that names the track. |
| `find(name: string)` | `object<Track>` | `frame` | `notFound` | Finds a track by its name. |

### `haylen.animation.BlendNodes`

A registry service. The blend nodes that plugins add by name, which animators name with the layers that they blend. The C++ layer calls it through `animation::BlendNodesClient` and implements it through `animation::BlendNodesProvider`.

In Lua: the module `haylen.animation` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `add(name: string, node: object<BlendNode>, owner: owner)` | `handle<BlendNode>` | `frame` | `invalid`, `stale` | Adds a blend node under a name until its owner ends or it is removed. |
| `remove(node: handle<BlendNode>)` | Nothing | `frame` | `stale` | Removes a blend node, and an animator that still blends with it fails at its next update with a sentence that names the blend node. |
| `find(name: string)` | `object<BlendNode>` | `frame` | `notFound` | Finds a blend node by its name. |

## The context assets

The assets of an app, which the asset manager of each engine loads by their paths relative to the content folder through the delivery of the content, keeps while something holds them and reloads in place in development, and the asset types that read them, whose one registry holds the types of the engine and the types that plugins add.

### `haylen.assets.Type`

An interface. How the assets of one type that a plugin adds load, such as the sets of the responses of the ears of a format that the engine does not read. The asset manager reads the file of each load on the I/O pool, after the content that is not on the device came down, and the type decodes it on a thread of the task pool into an asset, which the manager finalizes on the frame thread once the assets that it depends on loaded. The type stays valid while it is added. The C++ layer calls it through `assets::TypeClient` and implements it through `assets::TypeProvider`.

In Lua: Asset types decode their files on the threads of the workers, where Lua never runs, and scripts add asset types of their own with `assets.addType`, whose functions run on the frame thread.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `describe()` | `struct<Description>` | `frame` | None | Returns what the type is, which the registry reads once as the type is added. |
| `listExtensions(extensions: sink<Extension>)` | Nothing | `frame` | None | Writes the extensions of the files that load as the type into the sink, none for a type that every load names. |
| `listOptions(options: sink<Option>)` | Nothing | `frame` | None | Writes the options that the loads of the type take into the sink, so the manager refuses any other option before a load starts. |
| `decode(file: object<io.PackageReader>, request: struct<Asset.Request>)` | `object<Asset>` | `worker` | `invalid`, `failed`, `unsupported` | Decodes the file of a load into an asset, failing with `invalid` for options whose values the type does not take and with `failed` for a file that does not decode. It makes nothing that only the frame thread makes, which `Asset.finalize` does. |

#### The struct `Type.Description` of assets

What the type is.

| Field | Type | Description |
| --- | --- | --- |
| `name` | `string` | The name of the type, the id of its plugin, a dot and a name in `camelCase` with the dimension of the context of its value, such as `audio-sofa.hrtfSet`. |
| `reloads` | `bool` | Whether its assets update in place from a changed file through `Asset.reload`, while the assets of a type that does not leave the cache, so the next load reads the file again. |

#### The struct `Type.Extension` of assets

One extension of the files that load as the type when a load names no type.

| Field | Type | Description |
| --- | --- | --- |
| `text` | `string` | The extension in lowercase with its dot, such as `.sofa`. |

#### The struct `Type.Option` of assets

One option that the loads of the type take.

| Field | Type | Description |
| --- | --- | --- |
| `name` | `string` | The name of the option in `camelCase`, which neither `owner` nor `cancel` is, since every load keeps them for itself. |

### `haylen.assets.Asset`

An interface. One asset that a type of a plugin decoded from a file. The manager finalizes it once on the frame thread before any load hands it out, keeps it in the cache while something holds it and lets it go once with `release`, on whatever thread its last holder lets go, and no call reaches it after that. The C++ layer calls it through `assets::AssetClient` and implements it through `assets::AssetProvider`.

In Lua: The manager releases an asset on whatever thread its last holder lets go, where Lua may not run, and scripts receive the value of the asset as the `value` of the `Asset` that `assets.load` hands out.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `listDependencies(dependencies: sink<Dependency>)` | Nothing | `frame` | `failed` | Writes the assets that the asset needs into the sink, which load through the cache with their default options before `finalize` runs and stay loaded while it runs, so `finalize` takes them with `Assets.load`, which finds them loaded. |
| `finalize()` | Nothing | `frame` | `failed` | Makes what only the frame thread makes, such as the objects of the device of the GPU, once before any load hands the asset out. |
| `reload(file: object<io.PackageReader>, request: struct<Request>)` | Nothing | `frame` | `failed`, `unsupported` | Updates the asset in place from the changed file of a type that reloads, so every holder sees the new content, and keeps it as it was when the call fails. |
| `getValue()` | `instance` | `frame` | None | Returns the value of the asset, an object of a type that its plugin added to `haylen.core.Types`, which stays usable while the asset lives and which scripts and plugins read and call through the type registry. |
| `release()` | Nothing | `any` | None | Lets the asset go once nothing holds it. |

#### The struct `Asset.Dependency` of assets

An asset that the asset needs before it is finalized, such as an image that its file names.

| Field | Type | Description |
| --- | --- | --- |
| `type` | `string` | The name of the type of the asset. |
| `path` | `string` | The path of the file of the asset relative to the content folder. |

#### The struct `Asset.Request` of assets

What one load of an asset asks for.

| Field | Type | Description |
| --- | --- | --- |
| `path` | `string` | The path of the file relative to the content folder, or the name that stands for the bytes of a load from memory. |
| `options` | `variant` | The options of the load, a map whose keys its type lists, which may be empty. |

### `haylen.assets.Types`

A registry service. The asset types of the engine, which every load finds by its name or by the extension of its file, whose one registry holds the types of the engine, such as `texture` and `sound`, and the types that plugins add here under names that start with their ids, such as `audio-sofa.hrtfSet`, so the types of plugins load through the delivery of the content, the cache, the dependencies and the reloads of development as the types of the engine do. The C++ layer calls it through `assets::TypesClient` and implements it through `assets::TypesProvider`.

In Lua: Asset types decode their files on the threads of the workers, where Lua never runs, and scripts add asset types of their own with `assets.addType`.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `add(type: object<Type>, owner: owner)` | `handle<Type>` | `frame` | `invalid`, `stale` | Adds an asset type until its owner ends or it is removed, failing with `invalid` for a name without the id of a plugin in front, a name that another type has, an extension without its dot and an option that every load keeps for itself. |
| `replace(type: object<Type>, owner: owner)` | `handle<Type>` | `frame` | `invalid`, `stale` | Puts an asset type in the place of the type of the same name that another plugin added through this registry, until its owner ends or it is removed, when the type it replaced loads again, failing with `invalid` for a name that no type has, for the name of a type of the engine, whose loads hand out the objects of the engine and which a plugin of C++ replaces, and for what `add` refuses. The assets already in the cache stay as their type made them. |
| `addExtensions(type: string, extensions: list<string>, owner: owner)` | `handle<Type>` | `frame` | `invalid`, `stale` | Makes the files of more extensions load as an asset type when a load names no type, until the owner ends or they are removed, such as the files of a format that a decoder of `haylen.audio.Decoders` reads as `sound`. The extensions added last answer first, before the extensions of the types. It fails with `invalid` for a type that does not exist and for an extension that is not one dot followed by a name. |
| `remove(type: handle<Type>)` | Nothing | `frame` | `stale` | Removes an asset type, a replacement or extensions, while the assets that a type made stay with whoever holds them. |

### `haylen.assets.Assets`

A singleton service. The loads of assets of every type by their paths relative to the content folder, which share the cache, the delivery of the content and the reloads of development with the loads of scripts and of the engine, so a plugin holds an asset that a script loaded as the same asset. The C++ layer calls it through `assets::AssetsClient` and implements it through `assets::AssetsProvider`.

In Lua: Scripts load, preload and release assets through `haylen.assets`, whose values hold each asset while a Lua value holds it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `load(type: string, path: string, options: variant, owner: owner)` | `handle<Asset>` | `frame` | `invalid`, `notFound`, `failed`, `stale` | Loads an asset now and holds it, failing with `notFound` for a type that does not exist, with `invalid` for options that the type does not take and with `failed` for a file that is missing, that is not on the device, which only a load in the background brings, or that does not load. |
| `preload(type: string, path: string, options: variant, owner: owner, loaded: callback<Loaded>)` | Nothing | `frame` | `invalid`, `notFound`, `stale` | Loads an asset in the background, after the content that is not on the device came down, and calls the callback once on the frame thread with the asset, which it holds, or with the sentence of the failure. The end of the owner gives the load up and drops its callback. |
| `release(asset: handle<Asset>)` | Nothing | `frame` | `stale` | Lets an asset go, which leaves the cache once nothing else holds it. |
| `getValue(asset: handle<Asset>)` | `instance` | `frame` | `stale`, `unsupported` | Returns the value of an asset of a type of a plugin, failing with `unsupported` for an asset of a type of the engine, whose value is no object of the type registry. |

#### The struct `Assets.Loaded` of assets

How a load in the background ended.

| Field | Type | Description |
| --- | --- | --- |
| `asset` | `handle<Asset>` | The handle of the asset, which holds it until `release` or the end of the owner of the load, or 0 when the load failed. |
| `message` | `string` | The sentence of the failure, or an empty text. |

## The context audio

The audio of the engine, which the built-in plugin `haylen.audio` provides: the mixer that every sound, video and theme of an app plays through, its voices, buses, effects, listener and spatializer, the sounds and the streams that it reads, and the decoders of sound files.

The Lua modules that bind the context through its clients, whose names follow the verbs of the Lua API: `haylen.audio`.

### `haylen.audio.Sound`

An interface. Audio that the mixer plays, such as a sound that the engine decoded or streams from a file, or the audio of a plugin, which a mixer of a plugin reads through `open` and the built-in mixer plays as it plays a streamed sound. The C++ layer calls it through `audio::SoundClient` and implements it through `audio::SoundProvider`.

In Lua: the module `haylen.audio` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `getInfo()` | `struct<Info>` | `any` | None | Returns what the sound holds. |
| `open()` | `object<SoundStream>` | `any` | `failed` | Opens a stream that reads the frames of the sound from its start, which one thread at a time reads. |
| `share()` | `object<Sound>` | `any` | None | Returns another reference to the sound, such as the one that the mixer keeps while a voice plays it. |
| `release()` | Nothing | `any` | None | Lets go of one reference to the sound. |

#### The struct `Sound.Info` of audio

What a sound holds.

| Field | Type | Description |
| --- | --- | --- |
| `sampleRate` | `u32` | The samples of each second. |
| `channels` | `u32` | The channels of each frame. |
| `frames` | `u64` | The frames of the sound, or 0 when its file does not tell them. |
| `streamed` | `bool` | Whether the sound decodes while it plays instead of keeping its frames in memory. |

### `haylen.audio.SoundStream`

An interface. Frames of a sound or a file that decode one block after another into 32-bit floats interleaved by channel, in the channels and the sample rate of the sound, which one thread at a time reads. The C++ layer calls it through `audio::SoundStreamClient` and implements it through `audio::SoundStreamProvider`.

In Lua: Streams decode on the threads of the workers, where Lua never runs, and scripts play sounds through `haylen.audio`.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `getFormat()` | `struct<Format>` | `any` | None | Returns what the stream decodes. |
| `read(target: view)` | `u64` | `any` | `failed` | Decodes the next frames into the view, which holds whole frames of 32-bit floats, and returns how many frames it decoded, fewer than the view holds only where the stream ends or its data stops decoding. |
| `seek(frame: u64)` | Nothing | `any` | `invalid`, `failed` | Moves the stream to a frame. |
| `release()` | Nothing | `any` | None | Closes the stream. |

#### The struct `SoundStream.Format` of audio

What a stream decodes.

| Field | Type | Description |
| --- | --- | --- |
| `sampleRate` | `u32` | The samples of each second. |
| `channels` | `u32` | The channels of each frame. |
| `frames` | `u64` | The frames of the stream, or 0 when its file does not tell them. |

### `haylen.audio.Decoder`

An interface. Decodes the files of one sound format, such as a format that a plugin adds or reads in its own way, which `Decoders` holds. Any thread calls a decoder, so it keeps no state of a file, and each file that it opens gets a stream of its own. The C++ layer calls it through `audio::DecoderClient` and implements it through `audio::DecoderProvider`.

In Lua: Decoders read files on the threads of the workers, where Lua never runs, and scripts load the sounds of every format through `haylen.assets`.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `listExtensions(extensions: sink<Extension>)` | Nothing | `any` | None | Writes the extensions of the files of the format into the sink. |
| `recognizes(file: object<io.PackageReader>)` | `bool` | `any` | `failed` | Tells from the first bytes of a file whether it belongs to the format, reading only what that needs. |
| `open(file: object<io.PackageReader>)` | `object<SoundStream>` | `any` | `failed` | Opens a file that the decoder recognized and reads its header, failing with `failed` when its data does not decode. |

#### The struct `Decoder.Extension` of audio

One extension of the files of the format.

| Field | Type | Description |
| --- | --- | --- |
| `text` | `string` | The extension in lowercase with its dot, such as `.ogg`. |

### `haylen.audio.Effect`

An interface. Processes the sound of one voice or one bus inside the mixer, such as an effect that a plugin writes. The mixer prepares it on the frame thread each time it joins a voice or a bus, and processes it on the thread that mixes, where it neither allocates nor locks. The C++ layer calls it through `audio::EffectClient` and implements it through `audio::EffectProvider`.

In Lua: the module `haylen.audio` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `prepare(format: struct<Format>)` | Nothing | `frame` | `invalid`, `unsupported` | Prepares the effect for the format of the mixer and clears what it holds from earlier input. |
| `process(input: bytes, frames: u32)` | `bytes` | `realtime` | None | Processes interleaved frames of 32-bit floats, at most the `maxFrames` of the format that prepared the effect, and returns the processed frames, as many as the input holds, which stay valid until the next call. |
| `getTail()` | `f32` | `any` | None | Returns how many seconds the effect keeps sounding after its input falls silent, which is how long a finished voice lets its effects ring out. |
| `release()` | Nothing | `frame` | None | Lets go of the effect, which the mixer calls once no voice or bus processes it. |

#### The struct `Effect.Format` of audio

The format of the frames that an effect processes.

| Field | Type | Description |
| --- | --- | --- |
| `sampleRate` | `u32` | The samples of each second. |
| `channels` | `u32` | The channels of each frame. |
| `maxFrames` | `u32` | The most frames that one call of `process` passes. |

### `haylen.audio.Spatializer`

An interface. Turns the place of a positional voice relative to the listener into what the mix applies to it, such as the spatializer of a plugin that models a room, which the mixer asks on the frame thread whenever a voice moves or a setting changes and once in every update. The C++ layer calls it through `audio::SpatializerClient` and implements it through `audio::SpatializerProvider`.

In Lua: The mixer asks the spatializer for every positional voice in every update, which a call across the Lua boundary for each voice would make the hottest path of the audio, so scripts choose the settings of the built-in one through `haylen.audio`.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `spatialize(listener: struct<Listener>, emitter: struct<Emitter>, velocity: vec3, settings: struct<Spatialization>)` | `struct<SpatialMix>` | `frame` | `unsupported` | Returns how the listener hears the emitter with the settings of its space, where the velocity is the one that the emitter gives or the one that the mixer measured. |

#### The enum `Spatializer.Space` of audio

The space that a positional voice lives in, which picks its settings in the mixer and how it pans.

| Value | Description |
| --- | --- |
| `plane` | The plane of a 2D scene, in the units of the world at `z` 0, panned by the offset to the side of the listener. |
| `world` | The world of a 3D scene, in meters, panned by the direction from the listener. |

#### The enum `Spatializer.DistanceModel` of audio

How a positional voice fades between the minimum and the maximum distance of its space.

| Value | Description |
| --- | --- |
| `linear` | Reaches silence at the maximum distance with a rolloff of 1. |
| `inverse` | Fades by the inverse of the distance and stops fading at the maximum distance. |
| `exponential` | Fades by a power of the distance and stops fading at the maximum distance. |

#### The struct `Spatializer.Cone` of audio

The cone of a source that sounds louder in front of it, with its angles in radians from one side of the cone to the other.

| Field | Type | Description |
| --- | --- | --- |
| `innerAngle` | `f32` | The angle inside which the listener hears the full volume. |
| `outerAngle` | `f32` | The angle outside which the listener hears the outer gain. |
| `outerGain` | `f32` | The gain outside the outer cone, from 0 to 1. |
| `outerHighGain` | `f32` | The gain of the highs above 5000 hertz outside the outer cone, from 0 to 1. |

#### The struct `Spatializer.Falloff` of audio

How one voice fades with its distance from the listener in place of the settings of its space.

| Field | Type | Description |
| --- | --- | --- |
| `model` | `enum<DistanceModel>` | How the voice fades. |
| `minDistance` | `f32` | The distance within which the voice plays at its full volume. |
| `maxDistance` | `f32` | The distance where the fade ends. |
| `rolloff` | `f32` | How fast the voice fades. |

#### The struct `Spatializer.Emitter` of audio

The place that a positional voice sounds from.

| Field | Type | Description |
| --- | --- | --- |
| `space` | `enum<Space>` | The space of the emitter. |
| `position` | `vec3` | The position in the units of the space. |
| `measuresVelocity` | `bool` | Whether the mixer measures the velocity from the movement of the emitter between its updates instead of taking `velocity`. |
| `velocity` | `vec3` | The velocity in units of the space per second, which the Doppler effect reads. |
| `direction` | `vec3` | The direction that the cone faces. |
| `cone` | `struct<Cone>` | The cone of the emitter. |
| `ownFalloff` | `bool` | Whether the voice fades by `falloff` instead of the settings of its space. |
| `falloff` | `struct<Falloff>` | The fade of the voice. |

#### The struct `Spatializer.Listener` of audio

The point of the world that hears positional voices, in the units of the world.

| Field | Type | Description |
| --- | --- | --- |
| `position` | `vec3` | The position. |
| `forward` | `vec3` | The direction that the listener faces. |
| `up` | `vec3` | The up axis of the listener. |
| `velocity` | `vec3` | The velocity that the Doppler effect reads. |

#### The struct `Spatializer.Spatialization` of audio

How the positional voices of one space fade, pan and shift in pitch with their place relative to the listener, in the units of that space.

| Field | Type | Description |
| --- | --- | --- |
| `model` | `enum<DistanceModel>` | How the voices fade. |
| `minDistance` | `f32` | The distance within which a voice plays at its full volume. |
| `maxDistance` | `f32` | The distance where the fade ends. |
| `rolloff` | `f32` | How fast the voices fade. |
| `panDistance` | `f32` | The offset to the side at which a voice of the plane pans fully. |
| `doppler` | `f32` | The strength of the Doppler effect, 0 for none. |
| `speedOfSound` | `f32` | The speed of sound in units of the space per second. |
| `airAbsorption` | `f32` | The decibels of the highs that the air absorbs over each unit of distance. |

#### The struct `Spatializer.SpatialMix` of audio

What the mix applies to a positional voice on top of its own volume, pan and pitch.

| Field | Type | Description |
| --- | --- | --- |
| `gain` | `f32` | The gain from 0. |
| `pan` | `f32` | The pan from -1 on the left to 1 on the right. |
| `pitch` | `f32` | The ratio of the pitch. |
| `highGain` | `f32` | The gain of the highs above 5000 hertz, from 0 to 1. |
| `azimuth` | `f32` | The angle around the listener in radians, 0 in front and positive to the right. |
| `spread` | `f32` | How wide the voice sounds, from 0 to 1. |
| `elevation` | `f32` | The angle above the plane of the ears in radians. |
| `distance` | `f32` | The distance from the listener in meters. |

### `haylen.audio.Tap`

An interface. A tap on the master bus of the mixer, which hears each block of the mix as it leaves for the output, at the sample rate and in the channels of the mixer, such as to record the sound of the app or to send it to a plugin. The mix never waits for a tap and drops what does not fit. The C++ layer calls it through `audio::TapClient` and implements it through `audio::TapProvider`.

In Lua: the module `haylen.audio` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `read(target: view)` | `u64` | `any` | None | Moves the oldest frames that wait into the view, interleaved 32-bit floats in whole frames, and returns how many frames it moved. |
| `getDroppedFrames()` | `u64` | `any` | None | Returns the frames that the mix dropped because the tap was full. |
| `getFormat()` | `struct<Format>` | `any` | None | Returns the sample rate and the channels of the frames that the tap moves, which are those of the mix when the tap opened. |
| `getAvailableFrames()` | `u64` | `any` | None | Returns how many frames wait for the next read. |
| `isOpen()` | `bool` | `any` | None | Returns whether the mixer still feeds the tap, which it stops doing once the tap is released or the mix changes its layout. |
| `release()` | Nothing | `frame` | None | Closes the tap, which the mixer feeds no more. |

#### The struct `Tap.Format` of audio

The format of the frames of a tap.

| Field | Type | Description |
| --- | --- | --- |
| `sampleRate` | `u32` | The samples of each second. |
| `channels` | `u32` | The channels of each frame. |

### `haylen.audio.Playback`

An interface. One opening of the audio output, which the mixer starts and stops and releases when it closes the output. The start and the stop never fail, and a playback that stops working after it opened says why through `getFailure`, which the frame thread asks once per frame. The C++ layer calls it through `audio::PlaybackClient` and implements it through `audio::PlaybackProvider`.

In Lua: the module `haylen.audio` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `getFormat()` | `struct<Format>` | `any` | None | Returns what the playback plays. |
| `start()` | Nothing | `any` | None | Starts reading the mix. |
| `stop()` | Nothing | `any` | None | Stops reading the mix, which no call of the playback reads after it returns. |
| `isLocked()` | `bool` | `any` | None | Returns whether the playback waits for the person before it plays, where the platform keeps sound locked until a gesture. |
| `getFailure()` | `string` | `any` | None | Returns the sentence that says why the playback stopped working, which leaves the app without sound until the output opens again. |
| `release()` | Nothing | `any` | None | Closes the playback, which reads the mix no more. |

#### The struct `Playback.Format` of audio

What a playback plays, which the engine converts the mix to when it differs from the request, and the periods it keeps ahead of the speakers, which give the latency that apps read.

| Field | Type | Description |
| --- | --- | --- |
| `sampleRate` | `u32` | The samples of each second. |
| `channels` | `u32` | The channels of each frame, 1, 2, 4, 6 or 8, which play the speakers of mono, stereo, quad, 5.1 and 7.1 in the order of the named layouts of the mixer. |
| `periodFrames` | `u32` | The frames of one period, the most that the playback asks the mix for at once. |
| `periods` | `u32` | The periods that the playback keeps ahead of the speakers. |

### `haylen.audio.Mix`

An interface. The mix of the engine, which a playback of the audio output reads between its start and its stop from the one thread it plays on, such as the audio thread of the system or the run loop of a platform without threads. The engine keeps it until the playback that reads it is released. The C++ layer calls it through `audio::MixClient` and implements it through `audio::MixProvider`.

In Lua: the module `haylen.audio` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `render(frames: u32)` | `bytes` | `realtime` | None | Mixes the next frames, at most the `periodFrames` of the format of the playback, and returns them as interleaved 32-bit floats in that format with the front left and front right channels first. The samples stay valid until the next call, and the call allocates nothing. |

### `haylen.audio.Recording`

An interface. One opening of the audio input, which the engine starts once it read its format and stops and releases when the app closes the input. The start and the stop never fail, and a recording that stops working after it opened says why through `getFailure`. The C++ layer calls it through `audio::RecordingClient` and implements it through `audio::RecordingProvider`.

In Lua: the module `haylen.audio` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `getFormat()` | `struct<Format>` | `frame` | None | Returns what the recording writes, the request where the input takes it and its own rate and channels otherwise. |
| `start()` | Nothing | `frame` | None | Starts writing the samples of the input into the sink. |
| `stop()` | Nothing | `frame` | None | Stops writing into the sink, which no call of the recording writes into after it returns. |
| `getFailure()` | `string` | `frame` | None | Returns the sentence that says why the recording stopped working, such as a microphone that the person unplugged or a permission that the person took back. |
| `release()` | Nothing | `frame` | None | Closes the recording, which writes into its sink no more. |

#### The struct `Recording.Format` of audio

What a recording writes into its sink.

| Field | Type | Description |
| --- | --- | --- |
| `sampleRate` | `u32` | The samples of each second. |
| `channels` | `u32` | The channels of each frame. |

### `haylen.audio.Sink`

An interface. Where a recording of the audio input writes its samples, which the engine keeps until the recording that writes into it is released. The C++ layer calls it through `audio::SinkClient` and implements it through `audio::SinkProvider`.

In Lua: the module `haylen.audio` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `write(samples: bytes)` | `u64` | `realtime` | None | Writes frames of interleaved 32-bit float samples in the format of the recording from the one thread that records, and drops the frames that do not fit while the app reads behind. The call allocates nothing. |

### `haylen.audio.Mixer`

A singleton service. The mixer of an app, which every sound, video and theme plays through, so a plugin that provides it with a mixer of its own, such as one that mixes through another audio library, keeps every part of the engine and `haylen.audio` playing. The buses `master`, `music`, `sfx`, `ui` and `ambience` exist from the start, and a call with a voice that already ended changes nothing and answers what an ended voice has. The C++ layer calls it through `audio::MixerClient` and implements it through `audio::MixerProvider`.

In Lua: the module `haylen.audio` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `play(sound: object<Sound>, options: struct<PlayOptions>)` | `handle<Voice>` | `frame` | `failed`, `invalid`, `unsupported` | Starts a voice of a sound. When every voice is busy, the voice that is not music with the lowest priority stops to make room, and the limit of the sound may stop one of its own voices or start nothing, which answers a voice that already ended. |
| `playMusic(sound: object<Sound>, options: struct<MusicOptions>)` | `handle<Voice>` | `frame` | `failed`, `invalid`, `unsupported` | Plays one music track at a time, crossfading from the track before, and returns its voice. Asking for the track that plays keeps its voice and only changes its volume. |
| `getMusic()` | `object<Sound>` | `frame` | `notFound` | Returns the music track that plays, failing with `notFound` while none plays. |
| `playStream(stream: object<SoundStream>, options: struct<PlayOptions>)` | `handle<Voice>` | `frame` | `failed`, `invalid`, `unsupported` | Starts a voice of a live stream, such as the sound of a video or the samples that a script or a plugin pushes, which never ends by itself and plays until it is stopped. A read of the stream that returns fewer frames than the view holds means that the rest has not arrived yet, so the voice plays silence for them and reads again, and the voice never seeks the stream. |
| `stopMusic(fadeOut: f32)` | Nothing | `frame` | `invalid` | Fades the music track out and stops it. |
| `stop(voice: handle<Voice>, fadeOut: f32)` | Nothing | `frame` | `invalid` | Fades a voice out and stops it, which ends it at once. |
| `stopAll(fadeOut: f32)` | Nothing | `frame` | `invalid` | Fades every voice out and stops it. |
| `pause(voice: handle<Voice>)` | Nothing | `frame` | None | Pauses a voice for the app, which stays paused when a pause of the engine or of every voice ends. |
| `resume(voice: handle<Voice>)` | Nothing | `frame` | None | Resumes a voice that the app paused. |
| `isPaused(voice: handle<Voice>)` | `bool` | `frame` | None | Returns whether the app paused a voice. |
| `isActive(voice: handle<Voice>)` | `bool` | `frame` | None | Returns whether a voice plays or is paused, which a stopped voice is not, even while it fades out. |
| `getProcessMode(voice: handle<Voice>)` | `enum<core.ProcessMode>` | `frame` | None | Returns the process mode of a voice, `inherit` for a voice that ended. |
| `setVolume(voice: handle<Voice>, volume: f32)` | Nothing | `frame` | `invalid` | Sets the volume of a voice. |
| `getVolume(voice: handle<Voice>)` | `f32` | `frame` | None | Returns the volume of a voice. |
| `setPitch(voice: handle<Voice>, pitch: f32)` | Nothing | `frame` | `invalid` | Sets the pitch of a voice. |
| `getPitch(voice: handle<Voice>)` | `f32` | `frame` | None | Returns the pitch of a voice. |
| `setPan(voice: handle<Voice>, pan: f32)` | Nothing | `frame` | `invalid` | Sets the pan of a voice. |
| `getPan(voice: handle<Voice>)` | `f32` | `frame` | None | Returns the pan of a voice. |
| `setLowFrequencySend(voice: handle<Voice>, send: f32)` | Nothing | `frame` | `invalid` | Sets the share of a voice that the low-frequency channel plays. |
| `getLowFrequencySend(voice: handle<Voice>)` | `f32` | `frame` | None | Returns the share of a voice that the low-frequency channel plays. |
| `setEmitter(voice: handle<Voice>, emitter: struct<Spatializer.Emitter>)` | Nothing | `frame` | `invalid`, `unsupported` | Gives a voice its emitter, which makes it positional. |
| `getEmitter(voice: handle<Voice>)` | `struct<Spatializer.Emitter>` | `frame` | `notFound` | Returns the emitter of a positional voice, failing with `notFound` for a voice that is not positional. |
| `setPanningModel(voice: handle<Voice>, model: enum<PanningModel>)` | Nothing | `frame` | None | Sets how a positional voice sounds from its place. |
| `getPanningModel(voice: handle<Voice>)` | `enum<PanningModel>` | `frame` | None | Returns how a positional voice sounds from its place. |
| `getSpatialMix(voice: handle<Voice>)` | `struct<Spatializer.SpatialMix>` | `frame` | `notFound` | Returns what the spatializer gave a positional voice when it last placed it, failing with `notFound` for a voice that is not positional. |
| `setCursor(voice: handle<Voice>, seconds: f32)` | Nothing | `frame` | `invalid` | Moves the playback of a voice to a time, kept between 0 and the length of its sound, failing with `invalid` for a voice of a live stream. |
| `getCursor(voice: handle<Voice>)` | `f32` | `frame` | None | Returns the time in seconds that a voice plays. |
| `addEffect(voice: handle<Voice>, effect: object<Effect>)` | Nothing | `frame` | `invalid`, `unsupported` | Adds an effect at the end of the chain of a voice. |
| `removeEffect(voice: handle<Voice>, effect: object<Effect>)` | Nothing | `frame` | `notFound` | Takes an effect out of the chain of a voice. |
| `listEffects(voice: handle<Voice>, effects: sink<EffectEntry>)` | Nothing | `frame` | `failed` | Writes the effects of the chain of a voice into the sink in the order they process it, none for a voice that ended. |
| `setOcclusion(voice: handle<Voice>, occlusion: struct<Occlusion>)` | Nothing | `frame` | `invalid`, `unsupported` | Sets what lies between a positional voice and the listener. |
| `getOcclusion(voice: handle<Voice>)` | `struct<Occlusion>` | `frame` | None | Returns what lies between a voice and the listener, nothing for a voice that ended. |
| `setSend(voice: handle<Voice>, bus: handle<Bus>, level: f32)` | Nothing | `frame` | `invalid`, `stale` | Sends a share of a voice after its effects to another bus too, such as a bus with a reverb, where a level of 0 takes the send away. |
| `getSend(voice: handle<Voice>, bus: handle<Bus>)` | `f32` | `frame` | `stale` | Returns the level that a voice sends to a bus, 0 without a send. |
| `setVoiceBus(voice: handle<Voice>, bus: handle<Bus>)` | Nothing | `frame` | `stale` | Moves a voice to another bus while it plays, with its effects and sends. |
| `getVoiceBus(voice: handle<Voice>)` | `handle<Bus>` | `frame` | None | Returns the bus that a voice plays on, which a zone may route it to, or 0 for a voice that ended. |
| `addZone(zone: struct<Zone>, owner: owner)` | `handle<Zone>` | `frame` | `invalid`, `stale`, `unsupported` | Adds a zone that changes the positional voices inside it until its owner ends. |
| `setZone(zone: handle<Zone>, value: struct<Zone>)` | Nothing | `frame` | `invalid`, `stale`, `unsupported` | Changes a zone. |
| `removeZone(zone: handle<Zone>)` | Nothing | `frame` | `stale` | Removes a zone, whose voices go back to their own bus and sends. |
| `setLimit(sound: object<Sound>, limit: struct<Limit>)` | Nothing | `frame` | `failed`, `invalid`, `unsupported` | Limits the voices and the plays of a sound. |
| `getLimit(sound: object<Sound>)` | `struct<Limit>` | `frame` | `failed`, `notFound` | Returns the limit of a sound, failing with `notFound` for a sound without one. |
| `seedVariation(seed: u64)` | Nothing | `frame` | None | Seeds the generator behind the variation of pitch, which makes it repeatable. |
| `getVoiceCount()` | `u32` | `frame` | None | Counts the voices that play or are paused. |
| `isPlaying()` | `bool` | `frame` | None | Returns whether any voice plays now, which a paused, stopped or finished voice does not. |
| `pauseAll()` | Nothing | `frame` | None | Pauses every voice that exists now for the app, while voices that start later play. |
| `resumeAll()` | Nothing | `frame` | None | Resumes the voices that `pauseAll` paused. |
| `setHoldingPlays(holding: bool)` | Nothing | `frame` | None | Holds the plays of sounds, so a play starts nothing and answers a voice that already ended, while the voices that play go on, such as while the snapshots play steps again. |
| `isHoldingPlays()` | `bool` | `frame` | None | Returns whether the plays of sounds are held. |
| `createBus(options: struct<BusOptions>)` | `handle<Bus>` | `frame` | `invalid`, `stale`, `unsupported` | Creates a bus under its parent and returns it, failing with `invalid` for an empty name or a name that another bus has. |
| `findBus(name: string)` | `handle<Bus>` | `frame` | `notFound` | Returns the bus of a name. |
| `getBusName(bus: handle<Bus>)` | `string` | `frame` | `stale` | Returns the name of a bus. |
| `readBuses(buses: sink<BusStats>)` | Nothing | `frame` | `failed` | Writes what every bus plays now into the sink, in the order the mixer made them, the buses it starts with first. |
| `readEmitters(emitters: sink<Spatializer.Emitter>)` | Nothing | `frame` | `failed` | Writes the emitter of every positional voice into the sink, the paused voices among them, in the order the mixer holds its voices. |
| `setBusVolume(bus: handle<Bus>, volume: f32, fadeSeconds: f32)` | Nothing | `frame` | `invalid`, `stale` | Fades the volume of a bus. |
| `getBusVolume(bus: handle<Bus>)` | `f32` | `frame` | `stale` | Returns the volume of a bus. |
| `muteBus(bus: handle<Bus>)` | Nothing | `frame` | `stale` | Mutes a bus. |
| `unmuteBus(bus: handle<Bus>)` | Nothing | `frame` | `stale` | Lets a muted bus sound again. |
| `isBusMuted(bus: handle<Bus>)` | `bool` | `frame` | `stale` | Returns whether a bus is muted. |
| `setBusSession(bus: handle<Bus>, session: enum<BusSession>)` | Nothing | `frame` | `stale` | Sets whether the voices of a bus hold the audio session of the app while they play, which every bus does from the start, so a bus whose sounds should never take the speakers from other apps, such as the clicks of the interface, leaves the session to the others. A voice holds the session while it plays and its bus and every bus above it hold the session. |
| `getBusSession(bus: handle<Bus>)` | `enum<BusSession>` | `frame` | `stale` | Returns whether the voices of a bus hold the audio session of the app while they play. |
| `isHoldingSession()` | `bool` | `frame` | None | Returns whether a voice that holds the audio session plays now, which the session of the app follows in every frame. |
| `setBusProcessMode(bus: handle<Bus>, mode: enum<core.ProcessMode>)` | Nothing | `frame` | `stale` | Sets the process mode that the voices of a bus inherit, where `inherit` takes the mode of the parent bus. |
| `getBusProcessMode(bus: handle<Bus>)` | `enum<core.ProcessMode>` | `frame` | `stale` | Returns the process mode of a bus. |
| `setBusPanningModel(bus: handle<Bus>, model: enum<PanningModel>)` | Nothing | `frame` | `stale` | Sets the panning model that the voices of a bus inherit. |
| `getBusPanningModel(bus: handle<Bus>)` | `enum<PanningModel>` | `frame` | `stale` | Returns the panning model of a bus. |
| `addBusEffect(bus: handle<Bus>, effect: object<Effect>)` | Nothing | `frame` | `invalid`, `stale`, `unsupported` | Adds an effect at the end of the chain of a bus. |
| `removeBusEffect(bus: handle<Bus>, effect: object<Effect>)` | Nothing | `frame` | `notFound`, `stale` | Takes an effect out of the chain of a bus. |
| `listBusEffects(bus: handle<Bus>, effects: sink<EffectEntry>)` | Nothing | `frame` | `stale`, `failed` | Writes the effects of the chain of a bus into the sink in the order they process it. |
| `setListener(listener: struct<Spatializer.Listener>)` | Nothing | `frame` | `invalid`, `unsupported` | Places the listener, which places every positional voice for it at once. |
| `getListener()` | `struct<Spatializer.Listener>` | `frame` | None | Returns the listener. |
| `shiftOrigin(offset: dvec3)` | Nothing | `frame` | `invalid` | Moves the listener and every voice and zone of the space `world` to an origin moved by the offset, so each position is smaller by it and nothing sounds different, as the world moves with the origin of a 3D node tree. |
| `setSpatialization(space: enum<Spatializer.Space>, settings: struct<Spatializer.Spatialization>)` | Nothing | `frame` | `invalid`, `unsupported` | Sets how the positional voices of a space sound, which they follow at once. |
| `getSpatialization(space: enum<Spatializer.Space>)` | `struct<Spatializer.Spatialization>` | `frame` | None | Returns how the positional voices of a space sound. |
| `setSpatializer(spatializer: object<Spatializer>, owner: owner)` | Nothing | `frame` | `invalid`, `stale` | Places every positional voice with a spatializer, such as the spatializer of a plugin, until its owner ends and the built-in spatializer places them again. |
| `setHrtfSet(data: bytes)` | Nothing | `frame` | `invalid` | Gives the binaural voices that start from then on the responses of a head, in the bytes of a file of the `.hrtf` format at the sample rate of the mixer, or the head that the mixer generates for empty bytes. |
| `getHrtfSet()` | `bytes` | `frame` | `failed` | Returns the responses of the head that the binaural voices that start take, in the bytes of a file of the `.hrtf` format, or no bytes for the head that the mixer generates. |
| `getHeadphones()` | `enum<platform.AudioRoute.Headphones>` | `frame` | None | Returns whether headphones play the mix, which the voices of the panning model `auto` follow. |
| `getFormat()` | `struct<Format>` | `any` | None | Returns the format of the mix. |
| `getSpeaker(channel: u32)` | `enum<Speaker>` | `frame` | `invalid` | Returns the speaker that a channel of the mix plays to. |
| `hasDevice()` | `bool` | `frame` | None | Returns whether the mixer plays to an output at all, which a mixer that only keeps time does not. |
| `isOutputAvailable()` | `bool` | `frame` | None | Returns whether the mix reaches the output, which it does not while the system opens the output, refuses it or holds it. |
| `isOutputOpening()` | `bool` | `frame` | None | Returns whether the system still opens the output, which it does on a thread of its own when the mixer starts and when an interruption ends. |
| `getOutputState()` | `enum<OutputState>` | `frame` | None | Returns what the output does. |
| `getOutputLatency()` | `f32` | `frame` | None | Returns the seconds that the buffers of the open output hold between the mix and the speaker, 0 without one. |
| `isOutputMuted()` | `bool` | `frame` | None | Returns whether the engine silences the output after every bus, while the app state or a cover asks for it. |
| `isInterrupted()` | `bool` | `frame` | None | Returns whether an interruption of the system holds the output. |
| `restartOutput()` | Nothing | `frame` | `failed` | Opens the output again, such as after the system reset its audio services, while the voices go on. |
| `openTap(capacityFrames: u32)` | `object<Tap>` | `frame` | `invalid`, `outOfMemory` | Opens a tap on the master bus that holds the frames between two reads and hears every frame that the mix makes from then on, which is what the output plays, its mute included. |

#### The enum `Mixer.PanningModel` of audio

How a positional voice sounds from its place.

| Value | Description |
| --- | --- |
| `inherit` | Takes the model of the bus of the voice, where `master` resolves it to `auto`. |
| `auto` | Takes `hrtf` while headphones play the mix and `speakers` otherwise. |
| `speakers` | Pans the voice to the speakers of the layout. |
| `hrtf` | Plays the voice through the responses of the ears of a head, so on headphones it sounds from around, above and below the listener. |

#### The enum `Mixer.OutputState` of audio

What the output of the mixer does.

| Value | Description |
| --- | --- |
| `running` | The output plays. |
| `locked` | The output waits for the person to interact with the page, which browsers do before the first tap, click or key. |
| `suspended` | The output holds its sound while the app is in the background or an interruption holds it. |
| `unavailable` | No device plays the mix, while the device opens, without one or when the system refuses it. |

#### The enum `Mixer.Steal` of audio

Which voice of a sound a play beyond its limit of voices stops.

| Value | Description |
| --- | --- |
| `oldest` | Stops the voice that started first. |
| `quietest` | Stops the voice that sounds quietest. |
| `none` | Starts nothing. |

#### The enum `Mixer.BusSession` of audio

Whether the voices of a bus hold the audio session of the app while they play.

| Value | Description |
| --- | --- |
| `hold` | Its voices hold the session while they play. |
| `leave` | Its voices leave the session to the others, such as the clicks of the interface, which never take the speakers from other apps. |

#### The enum `Mixer.ZoneShape` of audio

The shape of the area of a zone.

| Value | Description |
| --- | --- |
| `box` | A box of its half extents around its center, turned by its rotation. |
| `sphere` | A sphere of its radius around its center. |

#### The enum `Mixer.Speaker` of audio

The speaker that a channel of the mix plays to.

| Value | Description |
| --- | --- |
| `mono` | The one speaker of a mono mix. |
| `frontLeft` | The front left speaker. |
| `frontRight` | The front right speaker. |
| `frontCenter` | The front center speaker. |
| `lowFrequency` | The low-frequency channel. |
| `backLeft` | The back left speaker. |
| `backRight` | The back right speaker. |
| `backCenter` | The back center speaker. |
| `sideLeft` | The side left speaker. |
| `sideRight` | The side right speaker. |
| `other` | A speaker without a place that the output reports. |

#### The struct `Mixer.PlayOptions` of audio

How a voice plays.

| Field | Type | Description |
| --- | --- | --- |
| `bus` | `handle<Bus>` | The bus that the voice plays through. |
| `volume` | `f32` | The volume from 0. |
| `pitch` | `f32` | The pitch, above 0. |
| `pitchVariation` | `f32` | The range around the pitch that each play picks its pitch from at random. |
| `pan` | `f32` | The pan from -1 to 1. |
| `lowFrequencySend` | `f32` | The share of the voice from 0 to 1 that the low-frequency channel plays. |
| `loop` | `bool` | Whether the voice repeats the part between the loop start and the loop end. |
| `fadeIn` | `f32` | The seconds that the voice fades in over. |
| `startAt` | `f32` | The second of the sound that the voice starts at. |
| `positional` | `bool` | Whether the voice sounds from the emitter. |
| `emitter` | `struct<Spatializer.Emitter>` | The emitter of a positional voice. |
| `processMode` | `enum<core.ProcessMode>` | Whether the voice plays while the engine is paused, where `inherit` takes the mode of its bus. |
| `effects` | `list<object<Effect>>` | The effects that process the voice in order before its bus. |
| `priority` | `u32` | The priority from 0 to 255, which decides the voice that a play stops when every voice plays. |
| `loopStart` | `f32` | The second where a loop starts again. |
| `loopEnd` | `f32` | The second where a loop ends, or 0 for the end of the sound. |
| `panningModel` | `enum<PanningModel>` | How a positional voice sounds from its place. |

#### The struct `Mixer.MusicOptions` of audio

How a music track plays.

| Field | Type | Description |
| --- | --- | --- |
| `bus` | `handle<Bus>` | The bus that the track plays through. |
| `volume` | `f32` | The volume from 0. |
| `fade` | `f32` | The seconds of the crossfade from the track before. |
| `loop` | `bool` | Whether the track repeats from the loop start. |
| `startAt` | `f32` | The second that the track starts at. |
| `loopStart` | `f32` | The second where a loop starts again. |
| `loopEnd` | `f32` | The second where a loop ends, or 0 for the end of the track. |

#### The struct `Mixer.Limit` of audio

The voices that one sound plays at once and the seconds of app time between two of its plays, which a limit of no voices and no cooldown removes.

| Field | Type | Description |
| --- | --- | --- |
| `voices` | `u32` | The voices at once, or 0 for any number. |
| `cooldown` | `f32` | The seconds between two plays. |
| `steal` | `enum<Steal>` | The voice that a play beyond the voices stops. |

#### The struct `Mixer.Occlusion` of audio

What lies between a positional voice and the listener, such as a wall or a door, each share from 0 to 1. The direct share lowers the voice and muffles its highs more, so 1 silences what the listener hears straight from it, and the reverb share lowers its sends to the buses of rooms.

| Field | Type | Description |
| --- | --- | --- |
| `direct` | `f32` | The share of the direct sound that the obstacles take. |
| `reverb` | `f32` | The share of the sends that the obstacles take. |

#### The struct `Mixer.Zone` of audio

An area of one space that changes the positional voices inside it, such as a cave or a hall, by routing them to its bus, sending them to its reverb bus, or both.

| Field | Type | Description |
| --- | --- | --- |
| `space` | `enum<Spatializer.Space>` | The space of the voices that the zone changes. |
| `shape` | `enum<ZoneShape>` | The shape of the area. |
| `center` | `vec3` | The center of the area. |
| `halfExtents` | `vec3` | The half extents of a box, each above 0. |
| `radius` | `f32` | The radius of a sphere, above 0. |
| `rotation` | `quat` | The rotation of a box. |
| `blend` | `f32` | The distance inside the edge over which the send grows from nothing to its level, 0 or more. |
| `bus` | `handle<Bus>` | The bus that the voices inside play on, or 0 to keep their own. |
| `reverbBus` | `handle<Bus>` | The bus that the voices inside send to, or 0 for none. |
| `send` | `f32` | The level of the send from 0 to 1. |
| `priority` | `i32` | The order of overlapping zones, where the highest wins. |

#### The struct `Mixer.BusOptions` of audio

How a bus is made.

| Field | Type | Description |
| --- | --- | --- |
| `name` | `string` | The name of the bus, which no other bus has. |
| `parent` | `handle<Bus>` | The bus that the new bus plays through. |

#### The struct `Mixer.EffectEntry` of audio

One effect of a chain of effects.

| Field | Type | Description |
| --- | --- | --- |
| `effect` | `object<Effect>` | The effect, which the mixer keeps and the sink reaches during its write alone. |

#### The struct `Mixer.BusStats` of audio

What a bus plays now.

| Field | Type | Description |
| --- | --- | --- |
| `bus` | `handle<Bus>` | The bus. |
| `name` | `string` | The name of the bus. |
| `voices` | `u32` | The voices that play through the bus itself. |
| `playing` | `u32` | The voices that play now. |
| `paused` | `u32` | The voices that are paused. |
| `processing` | `bool` | Whether the process mode of the bus runs in the current pause state. |

#### The struct `Mixer.Format` of audio

The format of the mix.

| Field | Type | Description |
| --- | --- | --- |
| `sampleRate` | `u32` | The samples of each second. |
| `channels` | `u32` | The channels of each frame, in the order of the layout of the mix. |

### `haylen.audio.Decoders`

A registry service. The decoders of sound files, which the `sound` asset type and every sound read their files through, starting with the decoders of the engine, of Ogg Vorbis and of WAV, FLAC and MP3. A file whose first bytes a decoder of a plugin recognizes opens through it before the decoders of the engine. The C++ layer calls it through `audio::DecodersClient` and implements it through `audio::DecodersProvider`.

In Lua: Decoders read files on the threads of the workers, where Lua never runs, and scripts load the sounds of the formats of plugins as `sound` assets through `haylen.assets`.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `add(decoder: object<Decoder>, owner: owner)` | `handle<Decoder>` | `frame` | `invalid`, `stale` | Adds a decoder until its owner ends or it is removed. |
| `remove(decoder: handle<Decoder>)` | Nothing | `frame` | `stale` | Removes a decoder, while the streams that it opened stay with whoever holds them. |
| `open(file: object<io.PackageReader>)` | `object<SoundStream>` | `any` | `failed`, `unsupported` | Opens a file through the decoder that recognizes it, failing with `unsupported` when none does. |

### `haylen.audio.Session`

A singleton service. The audio session of the app, which combines the requests of its owners into the one session of the system that `haylen.platform.AudioSession` applies: the session of `haylen.json` while a voice that holds the session plays and the requests of scripts and plugins, such as a plugin whose player of the platform plays a video or a call. Recording wins over playing alone, the voice mode holds while any request asks for it, the strongest category wins, the sound of other apps plays along only while every request accepts it, and the mixer yields to the strongest yield of the requests, so a plugin whose player holds the audio focus of the system lowers or pauses the mixer of the app instead of the mixer taking the focus back. The C++ layer calls it through `audio::SessionClient` and implements it through `audio::SessionProvider`.

In Lua: the module `haylen.audio` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `addRequest(request: struct<Request>, owner: owner)` | `handle<Request>` | `frame` | `invalid`, `stale`, `unsupported` | Adds a request until its owner ends or it is removed, which changes the session at once. |
| `removeRequest(request: handle<Request>)` | Nothing | `frame` | `stale` | Removes a request, which changes the session at once. |
| `getState()` | `struct<platform.AudioSession.State>` | `frame` | None | Returns the session that the requests combine into. |
| `getYield()` | `enum<Yield>` | `frame` | None | Returns what the mixer of the app does under the requests. |

#### The enum `Session.Yield` of audio

What the mixer of the app does while a request lasts.

| Value | Description |
| --- | --- |
| `none` | Plays on. |
| `duck` | Lowers every bus, so the player of the request plays over it. |
| `pause` | Holds every voice, which plays on once no request asks for a pause. |

#### The struct `Session.Request` of audio

What an owner needs of the audio session while its request lasts.

| Field | Type | Description |
| --- | --- | --- |
| `category` | `enum<platform.AudioSession.Category>` | How its sound shares the speakers with the sound of other apps. |
| `mixWithOthers` | `bool` | Whether the sound of other apps plays along, which only the category `playback` accepts, since ambient always mixes and solo ambient never does. |
| `record` | `bool` | Whether the owner records, such as a capture of the microphone. |
| `voice` | `bool` | Whether the owner needs the voice mode of a call. |
| `yield` | `enum<Yield>` | What the mixer of the app does while the request lasts. |

#### The event `Session.AudioSessionChanged` of audio

The session that the requests combine into changed, in the frame that it changed, after the session of the system took it.

| Field | Type | Description |
| --- | --- | --- |
| `active` | `bool` | Whether a request holds the session. |
| `category` | `string` | The name of the category, `ambient`, `soloAmbient` or `playback`. |
| `record` | `bool` | Whether a request records. |
| `voice` | `bool` | Whether a request asks for the voice mode. |
| `mixWithOthers` | `bool` | Whether the sound of other apps plays along. |
| `yield` | `string` | The name of what the mixer does, `none`, `duck` or `pause`. |

### `haylen.audio.Output`

A singleton service. The audio output that plays what the mixer of an app mixes, whose playback reads the mix on the realtime thread of the output. A runtime provides it where the audio library of the engine knows no output of the system, such as the page of a browser, whose playback is an audio worklet, or the output of a port, and a plugin provides it to play the mix anywhere else, such as the output of a professional sound card or a file. Without it the mixer plays through the device of the system that the audio library of the engine opens, and the mixer of a port with neither keeps time without sound, as a device that nobody hears would play. The C++ layer calls it through `audio::OutputClient` and implements it through `audio::OutputProvider`.

Without a provider: The mixer plays through the device of the system that the audio library of the engine opens, or keeps time without sound where the platform has none.

In Lua: the module `haylen.audio` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `open(request: struct<Request>, mix: object<Mix>)` | `object<Playback>` | `any` | `failed`, `unsupported` | Opens a playback of the output that reads the mix until it is released. The mixer opens it on a thread of its own, or on the frame thread where the platform has no other thread, and goes on without sound while the system takes its time, so the call may block until the system answers. |
| `getRouteChannels()` | `u32` | `any` | None | Returns the channels that a playback opened now for a request of 0 channels would play, which follow the speakers of the route of the output, such as the speakers of the page that a browser reports. The mixer reads them before it opens a playback and once per frame on the frame thread, and opens the output again once the mix would play other channels on them than on those it opened with. |
| `getRouteChanges()` | `u32` | `any` | None | Returns how many times the route of the output moved, such as to headphones that the person plugs in or to other speakers that the person picks, which the mixer reads once per frame on the frame thread and publishes as a route change of the output whenever the count grows, as the system outputs report theirs. The first speakers that the output learns, such as those that a page reads once its first output made its audio context, are no change, since the app heard no route before them. |

#### The enum `Output.Latency` of audio

How an output trades its delay for its power.

| Value | Description |
| --- | --- |
| `low` | The shortest delay that the output keeps without gaps. |
| `balanced` | A delay that suits most apps. |
| `powerSaving` | A longer delay that wakes the output less often. |

#### The struct `Output.Request` of audio

The output that the mixer asks for.

| Field | Type | Description |
| --- | --- | --- |
| `sampleRate` | `u32` | The samples of each second. |
| `channels` | `u32` | The channels of each frame, or 0 for the channels that the output plays itself, which the format of the playback reports. |
| `latency` | `enum<Latency>` | How the output trades its delay for its power. |

### `haylen.audio.Input`

A singleton service. The audio input of the app, such as the microphone of the device, which a plugin of the microphone provides together with its permission, since the engine owns no permission. A recording writes into the sink of the engine from the thread that records, and the audio session of the app records while a recording is open, as a call when it processes the voice. The C++ layer calls it through `audio::InputClient` and implements it through `audio::InputProvider`.

Without a provider: The app has no audio input, so `audio.openInput` fails with the code `unsupported`.

In Lua: the module `haylen.audio` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `open(request: struct<Request>, sink: object<Sink>)` | `object<Recording>` | `frame` | `denied`, `failed`, `unsupported` | Opens a recording of the input that writes into the sink once it starts, until it is released. A plugin fails with `denied` while the person has not granted the permission of the microphone, which the app asks for through the API of the plugin first. |

#### The enum `Input.Processing` of audio

What the input does to the samples before it writes them.

| Value | Description |
| --- | --- |
| `none` | Writes the samples as the input hears them. |
| `voice` | Cancels the echo of the speakers and lowers the noise around a voice, where the platform has it, for a call or a voice chat. |

#### The struct `Input.Request` of audio

The recording that the app asks for.

| Field | Type | Description |
| --- | --- | --- |
| `sampleRate` | `u32` | The samples of each second, or 0 for the rate of the input. |
| `channels` | `u32` | The channels of each frame, or 0 for the channels of the input. |
| `processing` | `enum<Processing>` | What the input does to the samples. |

## The context content

The protected releases of apps and the delivery of their content: the content keys that plugins of the process give next to the keys that the bootstrap of a release build compiles in, the transport that downloads the content, the sources of the packs that a store installs and the files of the local content store.

### `haylen.content.KeyProvider`

An interface. Gives the content keys that decrypt a protected release by their IDs, such as the keys that the service of an online game gives once the player signed in. Every thread asks it, the engine wipes every key once it derived its subkeys, and no key ever reaches Lua. The engine lets the provider go once with `release`, and no call reaches it after that. The C++ layer calls it through `content::KeyProviderClient` and implements it through `content::KeyProviderProvider`.

In Lua: Content keys never reach Lua, so only plugins of C and C++ give them.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `getKeyIds(ids: sink<KeyId>)` | Nothing | `any` | `failed` | Writes the ID of every key that the provider holds. |
| `getKey(id: bytes, target: view)` | `bool` | `any` | `failed` | Writes the 32 bytes of the key of an ID into the memory of a data view, and answers whether the provider holds the key. |
| `requestKey(id: bytes, done: callback<Answer>)` | Nothing | `any` | `failed` | Asks for a key that the provider does not hold yet, such as the key of later content, and calls the callback once, from any thread, with whether `getKey` gives it now. A provider that holds its keys from the start answers at once that it does not give it. |
| `release()` | Nothing | `any` | None | Lets the provider go once it was removed and no release asks it anymore. |

#### The struct `KeyProvider.KeyId` of content

The ID of a content key that a listing writes.

| Field | Type | Description |
| --- | --- | --- |
| `id` | `bytes` | The 32 bytes of the ID of the key. |

#### The struct `KeyProvider.Answer` of content

The answer to a request for a key.

| Field | Type | Description |
| --- | --- | --- |
| `given` | `bool` | Whether `getKey` gives the key now. |

### `haylen.content.PackSource`

An interface. Delivers packs, the content that a store installs apart from the app, such as an expansion that a store delivers on request. When the app loads an asset of a pack that the device lacks, the content manager asks each source in turn before it downloads from the content server. The registry lets the source go once with `release`, and no call reaches it after that. The C++ layer calls it through `content::PackSourceClient` and implements it through `content::PackSourceProvider`.

In Lua: Scripts add the sources of packs with `content.addPackSource`.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `acquire(pack: string, events: callback<Event>)` | Nothing | `frame` | `failed` | Delivers the pack with the name and reports it through the callback on the frame thread, any number of `progress` events and then exactly one `delivered`, `absent` or `failed`. |
| `release()` | Nothing | `any` | None | Lets the source go, after which no call reaches it. |

#### The enum `PackSource.EventKind` of content

What a source reports about the pack it delivers.

| Value | Description |
| --- | --- |
| `progress` | Bytes of the pack arrived. |
| `delivered` | The pack is on the device, in the folder of the event. |
| `absent` | The source does not deliver the pack, so the content manager asks the next source. |
| `failed` | The source failed to deliver the pack, for the reason of the message. |

#### The struct `PackSource.Event` of content

What a source reports about the pack it delivers.

| Field | Type | Description |
| --- | --- | --- |
| `kind` | `enum<EventKind>` | What the source reports. |
| `receivedBytes` | `u64` | The bytes of the pack that arrived, for `progress`. |
| `totalBytes` | `u64` | The bytes of the whole pack, for `progress`. |
| `folder` | `string` | The folder of the device that holds the shards of the pack, for `delivered`. |
| `message` | `string` | The sentence that says why the pack did not arrive, for `failed`. |

### `haylen.content.Store`

An interface. Opens the local content stores of apps, such as a storage of a device that a port or a plugin of the process knows. The registry lets the store go once with `release`, and no call reaches it after that. The C++ layer calls it through `content::StoreClient` and implements it through `content::StoreProvider`.

In Lua: The process opens the content store of an app before any engine or Lua runs.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `open(identifier: string)` | `object<StoreFiles>` | `any` | `denied`, `failed` | Opens the files of the content store of the app with the identifier. |
| `release()` | Nothing | `any` | None | Lets the store go, after which no call reaches it. |

### `haylen.content.StoreFiles`

An interface. The files of the local content store of one app by their names, which use `/` between folders, such as the files that a port keeps in a storage of its device. Reads of ranges may run on several threads at once, and the store makes every other call from one thread at a time. A call fails with `denied` when the device refuses the access, with `outOfMemory` when the device has no room left for the bytes and with `failed` when a file does not read or write. The content manager lets the files go once with `release`, and no call reaches them after that. The C++ layer calls it through `content::StoreFilesClient` and implements it through `content::StoreFilesProvider`.

In Lua: The local store holds the encrypted shards of the content, and every byte of every shard would pass through the Lua state.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `exists(name: string)` | `bool` | `any` | `denied`, `failed` | Returns whether a file exists. |
| `getSize(name: string)` | `u64` | `any` | `denied`, `failed` | Returns the size of a file, zero when it does not exist. |
| `readRange(name: string, offset: u64, target: view)` | Nothing | `any` | `denied`, `failed` | Fills the whole memory of the view from an offset of a file, failing with `failed` when the file ends first. |
| `write(name: string, data: bytes)` | Nothing | `any` | `denied`, `outOfMemory`, `failed` | Replaces a file with the bytes, durably once the call returns. |
| `append(name: string, data: bytes)` | `u64` | `any` | `denied`, `outOfMemory`, `failed` | Adds the bytes to the end of a file, which it creates when it is missing, and returns the offset where they start. They are durable only once `sync` returns. |
| `sync(name: string)` | Nothing | `any` | `denied`, `failed` | Makes the bytes that `append` added to a file durable. |
| `truncate(name: string, size: u64)` | Nothing | `any` | `denied`, `failed` | Shortens a file to the size. |
| `remove(name: string)` | Nothing | `any` | `denied`, `failed` | Removes a file, and does nothing for a file that does not exist. |
| `list(folder: string, names: sink<Name>)` | Nothing | `any` | `denied`, `failed` | Writes the names of the files in a folder into the sink. |
| `getAvailableSpace()` | `u64` | `any` | `failed` | Returns the bytes that the store may still add before the device refuses them. |
| `release()` | Nothing | `any` | None | Lets the files go, after which no call reaches it. |

#### The struct `StoreFiles.Name` of content

The name of a file that a listing writes.

| Field | Type | Description |
| --- | --- | --- |
| `name` | `string` | The name of the file inside the folder. |

### `haylen.content.UpdateScreen`

An interface. A screen that a plugin implements, which shows the content that the start of the app waits for, such as a screen in the art of the app with a game to play while it downloads. The C++ layer calls it through `content::UpdateScreenClient` and implements it through `content::UpdateScreenProvider`.

In Lua: The screen shows before the app starts, so no script implements it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `show()` | Nothing | `frame` | `failed` | Shows the screen, once the start of the app waits for content that downloads or that failed to come. |
| `update(progress: struct<Progress>)` | Nothing | `frame` | `failed`, `unsupported` | Runs once in each frame while the screen shows, with the progress of the content. |
| `render()` | Nothing | `frame` | `failed` | Draws the screen in each frame that draws while it shows, through `haylen.graphics2d.Canvases2D`. |
| `hide()` | Nothing | `frame` | None | Hides the screen, once the content came, or the screen leaves the registry. |

#### The struct `UpdateScreen.Progress` of content

Where the content that the start waits for stands.

| Field | Type | Description |
| --- | --- | --- |
| `receivedBytes` | `u64` | The bytes that arrived. |
| `totalBytes` | `u64` | The bytes that the start waits for, or 0 while the content manager looks for them on the device. |
| `failed` | `bool` | Whether the download failed, so the screen offers `retry` and, where the platform allows it, `quit`. |
| `canQuit` | `bool` | Whether the platform lets the app close itself. |
| `status` | `string` | The sentence that tells the person what downloads or why the content could not come, such as an offline device or a full disk. |

### `haylen.content.Transfer`

An interface. One download that a transport runs for the content manager. The content manager lets it go once with `release`, which ends a download that still runs without reporting anything more, and no call reaches it after that. The C++ layer calls it through `content::TransferClient` and implements it through `content::TransferProvider`.

In Lua: The transport downloads the content while the start of the app holds, before any script runs, and every byte of every shard would pass through the Lua state.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `cancel()` | Nothing | `frame` | None | Ends the download, which reports the event `failed` with the reason `cancelled`. |
| `isActive()` | `bool` | `frame` | None | Returns whether the download still runs. |
| `release()` | Nothing | `frame` | None | Lets the download go, which ends it without reporting anything more if it still runs. |

### `haylen.content.KeyProviders`

A registry service. The providers of content keys that plugins of the process add, which every protected release of the process asks after the keys that the bootstrap of the release build compiles in, so a plugin of the process that starts before the first app gives the keys that open its release. The C++ layer calls it through `content::KeyProvidersClient` and implements it through `content::KeyProvidersProvider`.

In Lua: Content keys never reach Lua, so only plugins of C and C++ add their providers.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `add(provider: object<KeyProvider>, owner: owner)` | `handle<KeyProvider>` | `frame` | `invalid`, `stale` | Adds a provider of content keys after the bootstrap and the providers added before it, under an owner whose end removes it. |
| `remove(provider: handle<KeyProvider>)` | Nothing | `frame` | `stale` | Removes a provider of content keys, so the releases that open from then on no longer ask it. |

### `haylen.content.PackSources`

A registry service. The sources of packs that plugins add, which the content manager asks in turn for a pack that the device lacks before it downloads from the content server, so the native plugin of a store delivers its packs without the code that loads an asset knowing where it comes from. The C++ layer calls it through `content::PackSourcesClient` and implements it through `content::PackSourcesProvider`.

In Lua: Scripts add the sources of packs with `content.addPackSource`.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `add(source: object<PackSource>, owner: owner)` | `handle<PackSource>` | `frame` | `invalid`, `stale` | Adds a source of packs after the sources added before it, under an owner whose end removes it. |
| `remove(source: handle<PackSource>)` | Nothing | `frame` | `stale` | Removes a source of packs, so the deliveries that start from then on no longer ask it. |

### `haylen.content.Stores`

A registry service. The local content stores that plugins of the process add, whose last one added opens the content store of every protected release that the process opens from then on, in the place of the store of the platform, such as the storage of a device that a plugin of a port knows. The C++ layer calls it through `content::StoresClient` and implements it through `content::StoresProvider`.

In Lua: The process opens the content store of an app before any engine or Lua runs.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `add(store: object<Store>, owner: owner)` | `handle<Store>` | `frame` | `invalid`, `stale` | Adds a store, which opens the content stores of the releases that open from then on, under an owner whose end removes it. |
| `remove(store: handle<Store>)` | Nothing | `frame` | `stale` | Removes a store, so the releases that open from then on take the store added before it or the store of the platform. |

### `haylen.content.UpdateScreens`

A registry service. The screens that plugins add, which show the content that the start of the app waits for in place of the screen that the engine draws: the progress of its download and, after a failure, its reason with the actions of the person. The screen added last shows, the screen of the engine shows while no plugin added one, and it shows in place of a screen whose function fails, with the failure in the log. A screen hears the input of the player through `haylen.input.Filters`. The C++ layer calls it through `content::UpdateScreensClient` and implements it through `content::UpdateScreensProvider`.

In Lua: The screen shows before the app starts, so no script of the app runs yet.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `add(screen: object<UpdateScreen>, owner: owner)` | `handle<UpdateScreen>` | `frame` | `stale` | Adds a screen under an owner, whose end removes it. It shows from the next frame that waits for content. |
| `remove(screen: handle<UpdateScreen>)` | Nothing | `frame` | `stale` | Removes a screen. A screen that shows hides first, and the screen added before it, or the screen of the engine, shows in its place. |
| `perform(action: enum<Action>)` | Nothing | `frame` | `unsupported` | Does what the person asked on the screen that shows. Fails with `unsupported` while no download failed and for `quit` on a platform that keeps apps from closing themselves, such as iOS. |

#### The enum `UpdateScreens.Action` of content

What the person asks after the content failed to come.

| Value | Description |
| --- | --- |
| `retry` | Tries the download again. |
| `quit` | Quits the app, where the platform lets an app close itself. |

### `haylen.content.Transport`

A singleton service. Downloads the immutable files that serve protected content, whole or by byte range, for the content manager: the built-in plugin `haylen.content.http` over HTTP, or a plugin that the app chooses in its place, such as one that downloads through the network of a store. A transport checks every response before a byte reaches the caller: its status, the range that the server sent and the length. A server may answer a range with the whole file, as a content delivery network does with a file it has not cached yet, and the transport then reports `whole` and streams the whole file. The C++ layer calls it through `content::TransportClient` and implements it through `content::TransportProvider`.

In Lua: The transport downloads the content while the start of the app holds, before any script runs, and every byte of every shard would pass through the Lua state.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `fetch(request: struct<Request>, events: callback<Event>)` | `object<Transfer>` | `frame` | `invalid`, `failed`, `unsupported` | Starts a download and reports what happens to it through the callback on the frame thread: `started` once, any number of `received` and then exactly one `completed` or `failed`, and nothing after that or after the transfer is released. |

#### The enum `Transport.EventKind` of content

What happened to a download.

| Value | Description |
| --- | --- |
| `started` | The server answered before the body, with what the fields `resumed`, `whole`, `validator` and `fileSize` say. |
| `received` | Bytes of the body arrived, in the field `data`. |
| `completed` | Every byte arrived. |
| `failed` | The download failed, for the reason of the fields `reason`, `status` and `message`. |

#### The enum `Transport.FailureReason` of content

Why a download failed.

| Value | Description |
| --- | --- |
| `offline` | The device has no network. |
| `timeout` | The download passed its deadline. |
| `cancelled` | The download was cancelled. |
| `network` | The connection failed. |
| `tls` | The secure connection failed. |
| `rangeUnsupported` | The server answered a range with bytes that the request does not take, such as a whole file of another size. |
| `status` | The server answered with a status that the request does not take, in the field `status`. |
| `interrupted` | The file changed on the server while the download resumed it. |

#### The struct `Transport.Request` of content

What one download asks for.

| Field | Type | Description |
| --- | --- | --- |
| `url` | `string` | The address of the file. |
| `offset` | `u64` | The first byte of the range. |
| `size` | `u64` | The length of the range, or 0 for the whole file. |
| `maximumSize` | `u64` | The most bytes that a whole file may hold. |
| `fileSize` | `u64` | The size of the whole file when the caller knows it, such as for a shard, so an answer with the whole file must have that size, or 0. |
| `held` | `u64` | The bytes of the range that a download that resumes holds already. |
| `validator` | `string` | The validator of the response that sent the bytes held, empty for a download that does not resume. |
| `timeoutMilliseconds` | `u64` | The deadline of the whole download. |

#### The struct `Transport.Event` of content

What happened to a download, with what it carries.

| Field | Type | Description |
| --- | --- | --- |
| `kind` | `enum<EventKind>` | What happened. |
| `resumed` | `bool` | For `started`, whether the server continues the bytes held. |
| `whole` | `bool` | For `started`, whether the server sends the whole file in place of the range, whose bytes then arrive from its first one. |
| `validator` | `string` | For `started`, the validator of the file, empty when the server named none that resuming can use. |
| `fileSize` | `u64` | For `started`, the size of the whole file when the server said it, or 0. |
| `data` | `bytes` | For `received`, the bytes that arrived, which stay valid while the callback runs. |
| `reason` | `enum<FailureReason>` | For `failed`, why the download failed. |
| `status` | `i32` | For `failed` with the reason `status`, the status of the server. |
| `message` | `string` | For `failed`, the sentence that says what happened. |

## The context conversation

The branching conversations of the app, which the built-in plugin `haylen.conversation` provides: the `conversation` asset of `.conversation` files, and the walks through a conversation that plugins of every language run, each with its line, its choices, its variables and the commands of the app that it ran.

The Lua modules that bind the context through its clients, whose names follow the verbs of the Lua API: `haylen.conversation`.

### `haylen.conversation.Function`

An interface. A function that a plugin or a script adds to the expressions of conversations, which a condition or an assignment calls by its name with its arguments in parentheses, such as `quests.done("find-key")` or `has("lamp", 2)`. The C++ layer calls it through `conversation::FunctionClient` and implements it through `conversation::FunctionProvider`.

In Lua: the module `haylen.conversation` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `call(arguments: variant)` | `variant` | `frame` | `invalid`, `failed` | Answers a call of the function. |

### `haylen.conversation.StepType`

An interface. A kind of step that a plugin or a script adds to conversations, which a step names by the key of the type with its arguments, such as `{"camera.shot": {"target": "smith"}}`, next to an optional `if`. The walk runs the step in its place, and the type sets variables of the walk by its answer. The C++ layer calls it through `conversation::StepTypeClient` and implements it through `conversation::StepTypeProvider`.

In Lua: the module `haylen.conversation` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `run(arguments: variant, variables: variant)` | `variant` | `frame` | `invalid`, `failed` | Runs a step of the type. |

### `haylen.conversation.Conversations`

A singleton service. The walks through conversations, each one read from the text of a `.conversation` document and ended by `release` or the end of its owner. The C++ layer calls it through `conversation::ConversationsClient` and implements it through `conversation::ConversationsProvider`.

In Lua: the module `haylen.conversation` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `create(document: string, node: string, owner: owner, options: struct<Options>)` | `handle<Walk>` | `frame` | `invalid`, `stale`, `unsupported` | Reads a conversation from the text of its document and starts a walk at a node, which runs to the first line, the first choices or the end. |
| `restore(document: string, saved: string, owner: owner)` | `handle<Walk>` | `frame` | `invalid`, `stale` | Reads a conversation from the text of its document and brings back a walk that `save` kept, where it stood. |
| `release(walk: handle<Walk>)` | Nothing | `frame` | `stale` | Ends a walk. |
| `getLine(walk: handle<Walk>)` | `struct<Line>` | `frame` | `stale` | Returns the line that a walk shows. The line stays valid until the next call of the service. |
| `getChoices(walk: handle<Walk>, choices: sink<Choice>)` | Nothing | `frame` | `stale` | Writes the choices that a walk offers, which their conditions allow, in the order that `choose` takes, or none while the walk shows a line or finished. |
| `isFinished(walk: handle<Walk>)` | `bool` | `frame` | `stale` | Tells whether a walk reached the end of its conversation. |
| `advance(walk: handle<Walk>)` | Nothing | `frame` | `invalid`, `stale` | Goes on from the line that a walk shows, to the next line, the next choices or the end. |
| `choose(walk: handle<Walk>, place: u32)` | Nothing | `frame` | `invalid`, `stale` | Takes a choice of those that `getChoices` returned and goes on from it. |
| `getVariable(walk: handle<Walk>, name: string)` | `variant` | `frame` | `stale` | Returns the value of a variable of a walk. |
| `setVariable(walk: handle<Walk>, name: string, value: variant)` | Nothing | `frame` | `invalid`, `stale` | Sets a variable of a walk, which the conditions of the next steps read. |
| `takeCommands(walk: handle<Walk>, commands: sink<Command>)` | Nothing | `frame` | `stale` | Writes the commands of the app that a walk ran since the last call, in the order they ran, and forgets them. |
| `save(walk: handle<Walk>)` | `string` | `frame` | `stale` | Keeps the state of a walk as text, which `restore` takes, so a saved game resumes the conversation where it stood. The text stays valid until the next call of the service. |

#### The struct `Conversations.Options` of conversation

How a walk starts.

| Field | Type | Description |
| --- | --- | --- |
| `variables` | `variant` | A map of the values of variables that lie over the defaults of the conversation, or null for none. |
| `seed` | `u64` | The seed of the generator that picks among the variants of a line, so the same seed walks the same way. |

#### The struct `Conversations.Line` of conversation

The line that a walk shows.

| Field | Type | Description |
| --- | --- | --- |
| `speaker` | `string` | Who speaks, which is empty for a line without a speaker. |
| `text` | `string` | The text of the line, a key of the localization catalog or the text itself, which is empty while the walk shows no line. |
| `tags` | `list<string>` | The tags of the line, such as a mood that the interface of the app shows. |

#### The struct `Conversations.Choice` of conversation

A choice that a walk offers.

| Field | Type | Description |
| --- | --- | --- |
| `text` | `string` | The text of the choice, a key of the localization catalog or the text itself. |

#### The struct `Conversations.Command` of conversation

A command of the app that a walk ran.

| Field | Type | Description |
| --- | --- | --- |
| `name` | `string` | The name of the command. |
| `arguments` | `variant` | The arguments of the command as the document writes them, or null for none. |

### `haylen.conversation.Functions`

A registry service. The functions that plugins and scripts add to the expressions of conversations, which every walk calls by their names while their owners last. The C++ layer calls it through `conversation::FunctionsClient` and implements it through `conversation::FunctionsProvider`.

In Lua: the module `haylen.conversation` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `add(name: string, function: object<Function>, owner: owner)` | `handle<Function>` | `frame` | `invalid`, `stale` | Adds a function under a name of letters, digits, `_` and `.` that starts with a letter, such as `quests.done`, under an owner whose end removes it. Fails with `invalid` for another name and for a name that another function takes. |
| `remove(function: handle<Function>)` | Nothing | `frame` | `stale` | Removes a function, so an expression that calls it fails with a sentence that names it. |

### `haylen.conversation.StepTypes`

A registry service. The kinds of steps that plugins and scripts add to conversations, which a step names by their keys while their owners last. The C++ layer calls it through `conversation::StepTypesClient` and implements it through `conversation::StepTypesProvider`.

In Lua: the module `haylen.conversation` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `add(key: string, type: object<StepType>, owner: owner)` | `handle<StepType>` | `frame` | `invalid`, `stale` | Adds a kind of step under a key of the id of its plugin, a dot and a word, such as `camera.shot`, under an owner whose end removes it. Fails with `invalid` for a key without a dot and for a key that another kind takes. |
| `remove(type: handle<StepType>)` | Nothing | `frame` | `stale` | Removes a kind of step, so a walk that reaches a step of it fails with a sentence that names its key. |

## The context core

The kernel, which every plugin reaches and none removes: the stages of the frame, the plugin set, the log, the accounting of memory, the process, the owners of registrations, the types, the events, the jobs, the requests of frames, the profiler, the holds of the start of the app and the snapshots of the state of a simulation.

The Lua modules that bind the context through its clients, whose names follow the verbs of the Lua API: `haylen.events`, `haylen.snapshots`, `haylen.stages`, `haylen.types`.

### The stages of core

| Stage | Per view | Description |
| --- | --- | --- |
| `haylen.stage.platform` | No | Runs first in every frame: the covers of native screens, the viewport and the safe area, the news of the window and the devices, the events that plugins of the process published and the replies of the platform. |
| `haylen.stage.input` | No | Runs in every frame after `platform`: the input of the player reaches the listeners of the input in the order it arrived, then the gamepads, the action map and the gestures update. |
| `haylen.stage.preUpdate` | No | Runs in every frame of an app in the foreground after `input`, also in a frame that an app that redraws on change skips: the start of the app once its holds ended, the assets that finished loading and the event loop of the scheduler. |
| `haylen.stage.fixedUpdate` | No | Runs once for each fixed step that the clock owes, with the seconds of the step, before the scenes take the same step. |
| `haylen.stage.update` | No | Runs once in each frame that updates the app, after the timers and the tweens and before the scenes update. |
| `haylen.stage.lateUpdate` | No | Runs after the scenes updated, such as for the transforms of nodes that the scenes moved. |
| `haylen.stage.prepareRender` | No | Runs once in each frame that draws, before any view draws, once the views of the frame are known. |
| `haylen.stage.render` | Yes | Runs once for each view of the frame that shows the current scene, after the scenes of the view drew, with the view. |
| `haylen.stage.ui` | Yes | Runs once for each view of the frame after the interface of its scenes, with the view. |
| `haylen.stage.overlay` | No | Runs once in each frame that draws, above every view, the error screen and the status bar. |
| `haylen.stage.endFrame` | No | Runs once in each frame that draws, after the frame was submitted to the GPU. |

#### The enum `ProcessMode` of core

How something behaves while the engine is paused. Scenes, autoloads, timers, tweens and sounds each have one. The mode `inherit` takes the mode of the parent, such as the scene below on the stack or the scene that owns a tween, and resolves to `pausable` at the root.

| Value | Description |
| --- | --- |
| `inherit` | Takes the mode of the parent. |
| `pausable` | Runs while the game runs and stops while it is paused. |
| `whenPaused` | Runs only while the game is paused, such as a pause menu. |
| `always` | Runs whether the game is paused or not. |
| `disabled` | Never runs. |

#### The enum `MotionReduction` of core

What a tween or a scene transition does while the system asks for reduced motion: it keeps playing as it is, plays in a quarter of its time, or skips to its end.

| Value | Description |
| --- | --- |
| `keep` | Keeps playing as it is. |
| `shorten` | Plays in a quarter of its time. |
| `skip` | Skips to its end. |

### `haylen.core.TypeAccessors`

An interface. The accessors of the objects of a type that a plugin registers through `Types.add`, which the engine calls with the object in `target`, such as the inspector that lists a property or a tween that animates it. A property and a method are named by their place in the definition of the type. The C++ layer calls it through `core::TypeAccessorsClient` and implements it through `core::TypeAccessorsProvider`.

In Lua: the module `haylen.types` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `read(target: instance, property: u32)` | `variant` | `frame` | `invalid`, `stale` | Reads a property of the object. |
| `write(target: instance, property: u32, value: variant)` | Nothing | `frame` | `invalid`, `stale` | Writes a property of the object, which the engine calls only for a property that is not read-only, with a value of the kind of the property. |
| `invoke(target: instance, method: u32, arguments: list<variant>)` | `variant` | `frame` | `invalid`, `stale`, `failed` | Calls a method of the object with as many arguments as the method takes. |
| `isValid(target: instance)` | `bool` | `frame` | None | Tells whether the object is still usable, such as an object whose resource went away, and nothing else of it is read when it is not. |

### `haylen.core.SnapshotPart`

An interface. A part of the state of an app that the steps of its simulation change, such as the bodies of a physics world or the state of a game, which a plugin adds to `Snapshots` under a name. The part keeps its own states by the number of their steps, so it holds whatever it needs to come back, such as the objects that a step destroyed. The C++ layer calls it through `core::SnapshotPartClient` and implements it through `core::SnapshotPartProvider`.

In Lua: the module `haylen.snapshots` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `save(step: u64)` | `u64` | `frame` | `failed` | Keeps the state of the part as the state of a step, in place of what it kept for the same step, and answers the hash of that state, which every machine that holds the same state computes alike. |
| `restore(step: u64)` | Nothing | `frame` | `notFound`, `failed` | Takes the part back to the state that it kept for a step. |
| `discard(before: u64)` | Nothing | `frame` | None | Forgets the states of the steps before one, which no restore asks for again. |

### `haylen.core.BackgroundTask`

An interface. A task that the system runs the app for in the background, which the plugin that scheduled it starts, and which tells the system how the app finished it. The C++ layer calls it through `core::BackgroundTaskClient` and implements it through `core::BackgroundTaskProvider`.

In Lua: the module `haylen` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `finish(succeeded: bool)` | Nothing | `frame` | `failed` | Tells the system that the app finished the task, such as with `setTaskCompleted` of `BGTask` or the result of a worker of WorkManager, once the app finished it or its seconds passed. |

### `haylen.core.ErrorScreen`

An interface. A screen that a plugin implements, which shows the error that stopped the app with its message, its place in the code, its stack and the actions of the person, such as a screen in the art of a studio or one that sends the report to a server of the app. The C++ layer calls it through `core::ErrorScreenClient` and implements it through `core::ErrorScreenProvider`.

In Lua: The screen shows once an error stopped the scripts of the app, so no script implements it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `show(stopped: struct<Error>)` | Nothing | `frame` | `failed`, `unsupported` | Shows an error, in place of the error that showed before when one did. |
| `update()` | Nothing | `frame` | `failed` | Runs once in each frame while the screen shows, after the input of the frame. |
| `render()` | Nothing | `frame` | `failed` | Draws the screen in each frame that draws while it shows, through `haylen.graphics2d.Canvases2D`, in place of the views of the app. |
| `hide()` | Nothing | `frame` | None | Hides the screen, once the app goes back, restarts or stops, or the screen leaves the registry. |

#### The struct `ErrorScreen.Error` of core

The error that stopped the app.

| Field | Type | Description |
| --- | --- | --- |
| `message` | `string` | The message of the error without its place. |
| `file` | `string` | The file of the package where the error rose, or an empty text. |
| `line` | `i32` | The line of that file, or 0. |
| `stack` | `string` | The stack of calls that led to the error, one call on each line with the innermost first, or an empty text. |
| `report` | `string` | The whole error as the log and the clipboard receive it. |
| `phase` | `string` | The step of the app that failed, such as `startup`, `lifecycle` or `frame`. |
| `resumable` | `bool` | Whether a fix that development reloads resumes the app, since the code that failed runs again. |
| `canGoBack` | `bool` | Whether the app recovers from its errors, so `back` goes back to it. |
| `canClose` | `bool` | Whether another app launched the app, so `close` closes it. |

### `haylen.core.StageHook`

An interface. A hook of a stage of the frame that a plugin adds while the app runs. The C++ layer calls it through `core::StageHookClient` and implements it through `core::StageHookProvider`.

In Lua: the module `haylen.stages` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `run(context: struct<Context>)` | Nothing | `frame` | `unsupported`, `failed` | Runs the hook in a run of its stage. |

#### The struct `StageHook.Context` of core

What a run of a hook receives.

| Field | Type | Description |
| --- | --- | --- |
| `stage` | `name` | The name of the stage that runs. |
| `frame` | `u64` | The number of the frame. |
| `delta` | `f64` | The seconds since the last frame. |
| `step` | `f64` | The seconds of the fixed step of the app, by which the stage `haylen.stage.fixedUpdate` advances. |

### `haylen.core.ProcessModeSource`

An interface. The process mode that a timer or a tween of the mode `inherit` follows, such as the mode of the scene that owns it, which can change while the timer or the tween lives. The C++ layer calls it through `core::ProcessModeSourceClient` and implements it through `core::ProcessModeSourceProvider`.

In Lua: Scripts give a timer or a tween the mode of its owner through the `owner` of its options, and the engine follows the `processMode` of that owner, so no script implements a source.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `getProcessMode()` | `enum<ProcessMode>` | `frame` | None | Returns the mode to follow now, where `inherit` counts as `pausable`. |
| `release()` | Nothing | `frame` | None | Lets go of the source, which its receiver calls once the timer or the tween ended. |

### `haylen.core.Application`

An interface. The application of the apps of one kind that a language runtime runs, which hears when the engine of such an app starts, with the entry of the app and the kernel of its engine, and when it stops. The runtime runs the code of the app in between through the services of the engine, such as the hooks of the stages of the frame. In development it reloads the changed sources of the app and takes the messages of the debugger client of `haylen app run --debugger-port`, which it answers through `haylen.platform.DebugChannel`. The C++ layer calls it through `core::ApplicationClient` and implements it through `core::ApplicationProvider`.

In Lua: A language runtime is a plugin of the process that adds its kind before any app starts, so scripts never implement one.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `start(entry: bytes, form: enum<Form>, engine: kernel)` | Nothing | `frame` | `failed` | Starts the app once the plugins of its engine started, such as by running its entry. A failure shows the error screen with its sentence. |
| `reload(path: string, source: bytes)` | `enum<Change>` | `frame` | `failed` | Reloads a changed file of the folder of the entry in development, such as a source that the developer saved, and answers what the reload did. A failure, such as a source that does not compile, rejects the change with its sentence and keeps the app as it was, and a removed file restarts the app without a call. |
| `receiveDebugMessage(message: string)` | Nothing | `frame` | None | Takes a message of the debugger client in development, the JSON text of a request of the Debug Adapter Protocol, such as `setBreakpoints` or `continue`. The runtime answers through `haylen.platform.DebugChannel`, and while it halts the app it pumps the channel, which hands it the messages that arrive meanwhile. A runtime without a debugger answers every request with a failure. |
| `disconnectDebugger()` | Nothing | `frame` | None | Tells the runtime that the debugger client left, so it forgets its breakpoints and lets a halt go. |
| `isHalted()` | `bool` | `frame` | None | Answers whether the runtime holds the code of the app halted, such as at a breakpoint, while the window of the platform keeps the platform responsive. |
| `stop()` | Nothing | `frame` | None | Stops the app before the plugins of its engine stop, such as before a restart. |

#### The enum `Application.Change` of core

What the reload of a changed source did.

| Value | Description |
| --- | --- |
| `inPlace` | The runtime took the change while the app runs, keeping the state of the app. |
| `nextLoad` | The app reads the source the next time it loads it, so nothing changes now. |
| `restart` | The change needs the app to start again, which the whole batch of changes does. |

#### The enum `Application.Form` of core

What the entry that starts an app holds.

| Value | Description |
| --- | --- |
| `source` | The source as the developer wrote it, in a package that no compiler of the runtime ran on, such as a folder that the player plays directly. |
| `compiled` | The code that the compiler of the runtime wrote for the source, which the runtime checks as it loads it, since a package that an app downloads holds plain files. |

### `haylen.core.Plugins`

A singleton service. The plugins of the plugin set of the process and of the engine, in the order they start. The C++ layer calls it through `core::PluginsClient` and implements it through `core::PluginsProvider`.

In Lua: the module `haylen.plugins` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `getCount()` | `u32` | `frame` | None | Returns the number of plugins of the set. |
| `describe(index: u32)` | `struct<Info>` | `frame` | `notFound` | Describes the plugin at a place of the start order. |

#### The enum `Plugins.Scope` of core

Whether a plugin starts with each engine or once for the process.

| Value | Description |
| --- | --- |
| `engine` | The plugin starts and stops with each engine. |
| `process` | The plugin starts once for the process and outlives every engine. |

#### The struct `Plugins.Info` of core

What the plugin set knows of a plugin, whose texts stay valid while the plugin is loaded.

| Field | Type | Description |
| --- | --- | --- |
| `id` | `string` | The id of the plugin, such as `haylen.ui`. |
| `name` | `string` | The name of the plugin that people read. |
| `version` | `string` | The version of the plugin. |
| `scope` | `enum<Scope>` | The scope of the plugin. |
| `started` | `bool` | Whether the plugin runs now. |

### `haylen.core.AppConfig`

A singleton service. The sections of `haylen.json` that the plugins of the app read, which the `sections` of their `plugin.json` and the sections that their definitions read name, as the engine read them when the app started. The C++ layer calls it through `core::AppConfigClient` and implements it through `core::AppConfigProvider`.

In Lua: the module `haylen.plugins` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `getSection(name: string)` | `string` | `frame` | None | Returns the JSON text of a section of `haylen.json` that a plugin of the app reads, as `haylen.json` writes it, or an empty text when `haylen.json` has no section of that name. |

### `haylen.core.Log`

A singleton service. The log of the engine, which writes every record to the log of the platform, the recent log of the debug tools and the sinks that plugins add. The C++ layer calls it through `core::LogClient` and implements it through `core::LogProvider`.

In Lua: the module `haylen.log` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `write(record: struct<Record>)` | Nothing | `any` | `unsupported` | Writes a record. A record may chain a `Context`. |
| `addSink(sink: callback<Record>, options: struct<SinkOptions>)` | Nothing | `frame` | `invalid`, `unsupported` | Adds a sink that receives every record that reaches the log from now on, of the engine, the scripts and the plugins, with its message as the log prints it, on the thread that writes the record, until its owner ends. The sink neither writes to the log nor adds or removes sinks. |

#### The enum `Log.Level` of core

How serious a record is.

| Value | Description |
| --- | --- |
| `debug` | Details for whoever debugs the plugin. |
| `info` | What happened. |
| `warning` | Something that may be wrong. |
| `error` | Something that failed. |

#### The struct `Log.Record` of core

One record of the log.

| Field | Type | Description |
| --- | --- | --- |
| `level` | `enum<Level>` | How serious the record is. |
| `message` | `string` | The sentence of the record. |

#### The struct `Log.Context` of core

Chains to a record the plugin that writes it, whose id the log puts in brackets in front of the message.

| Field | Type | Description |
| --- | --- | --- |
| `plugin` | `string` | The id of the plugin, such as `maps`. |

#### The struct `Log.SinkOptions` of core

How a sink receives the records.

| Field | Type | Description |
| --- | --- | --- |
| `owner` | `owner` | The owner whose end removes the sink, or 0 for a sink that lasts as long as the process. |

### `haylen.core.Memory`

A singleton service. The accounting of the memory that plugins allocate themselves by category, which the statistics of the engine show next to the memory of the engine. The C++ layer calls it through `core::MemoryClient` and implements it through `core::MemoryProvider`.

In Lua: Plugins of C and C++ track the memory that they allocate themselves from any thread, where Lua never runs, and scripts read the memory of every category in `memory.tracked` of `debug.stats`.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `track(category: name, bytes: i64)` | Nothing | `any` | None | Counts bytes that a plugin allocated, or released with a negative count, under a category, such as `maps.tiles`. |
| `getUsage(category: name)` | `struct<Usage>` | `any` | `notFound` | Returns the memory of a category. |
| `listUsages(usages: sink<Category>)` | Nothing | `any` | None | Hands the memory of every category that a plugin counted bytes under to the sink, one category at a time. |

#### The struct `Memory.Usage` of core

The memory of one category.

| Field | Type | Description |
| --- | --- | --- |
| `bytes` | `i64` | The bytes that the category holds now. |
| `peak` | `i64` | The most bytes that the category held at once. |

#### The struct `Memory.Category` of core

The memory of one category, with its name.

| Field | Type | Description |
| --- | --- | --- |
| `name` | `name` | The category, such as `maps.tiles`. |
| `bytes` | `i64` | The bytes that the category holds now. |
| `peak` | `i64` | The most bytes that the category held at once. |

### `haylen.core.Process`

A singleton service. The process that plays the apps, which outlives every engine that it makes. The C++ layer calls it through `core::ProcessClient` and implements it through `core::ProcessProvider`.

In Lua: The process outlives every Lua state that its engines run, and a script ends its own app with `haylen.quit`.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `exit(status: i32, reason: string)` | Nothing | `any` | `invalid`, `unsupported` | Ends the process before its first engine starts, with the exit status and the reason that the log keeps, such as a store client that starts the app again through itself. Only the start of a plugin of the process and the hooks of the launch phases end the process, which ends once the hook that asked returns. |
| `holdEngine(reason: string, owner: owner)` | Nothing | `any` | `invalid`, `stale` | Keeps an engine running until the owner ends, and starts one when none runs, such as for the car display of CarPlay, a media service that a car connects to or a message from a watch. The engine runs while a hold or a window lasts, also without a window, and the app reads the reason of the oldest hold that lasts as the reason it started. A hold never keeps a process that the system ends. |

### `haylen.core.PluginParameters`

A singleton service. The values of the parameters of the plugins whose engine parts the program of the process holds, which the kernel provides from the start of the process, before any package opens, so a plugin of the process reads them in its start as a plugin of an engine does. The C++ layer calls it through `core::PluginParametersClient` and implements it through `core::PluginParametersProvider`.

In Lua: The Lua of a plugin reads its parameters through the handle that `bridge.plugin` returns.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `get(plugin: string)` | `variant` | `any` | `notFound` | Returns the values of the parameters of a plugin, a map of each name to its value over the defaults of `plugin.json`, with the secret parameters that the plugin ships in the program of the app, and an empty map for a plugin without parameters. |

### `haylen.core.Lifetimes`

A singleton service. The owners of what plugins register, each one a lifetime of the kernel. When an owner ends, every registration, listener, sink, task and hold made under it ends and its callbacks are released once, on the frame thread. An owner of 0 belongs to nothing and never ends. The C++ layer calls it through `core::LifetimesClient` and implements it through `core::LifetimesProvider`.

In Lua: Scripts name owners, such as a scene or a node, each of which holds a lifetime of the kernel, so no script handles a lifetime itself.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `create(options: struct<Options>)` | `owner` | `frame` | `stale`, `unsupported` | Makes an owner, which lasts until it is ended or its parent ends. |
| `end(target: owner)` | Nothing | `frame` | None | Ends an owner with the owners made under it, which releases the callbacks of everything registered under them. Ending an owner that ended already does nothing. |
| `isEnded(target: owner)` | `bool` | `any` | None | Tells whether an owner ended. |
| `addEndAction(target: owner, callback: callback<Ended>)` | `handle<EndAction>` | `frame` | `invalid`, `stale` | Calls a callback once on the frame thread when an owner ends and releases it then, so the provider of a registry ends the entries of an owner with it. |
| `removeEndAction(action: handle<EndAction>)` | Nothing | `frame` | None | Removes an action before its owner ends and releases its callback at once, so an owner that lives long keeps nothing of a registration that left before it. Removing an action that ran or left does nothing. |

#### The struct `Lifetimes.Options` of core

How an owner is made.

| Field | Type | Description |
| --- | --- | --- |
| `parent` | `owner` | The owner whose end also ends the new owner, or 0 for an owner that ends only when it is ended. |

#### The struct `Lifetimes.Ended` of core

An owner that ended, which a callback of `addEndAction` receives.

| Field | Type | Description |
| --- | --- | --- |
| `target` | `owner` | The owner that ended. |

### `haylen.core.Types`

A registry service. The type registry of the engine, which the inspector, tweens by property, serializers and the bindings of every language read: a plugin registers its types with their properties, methods and events, and reads and writes the properties of any registered type by their names, found once. The C++ layer calls it through `core::TypesClient` and implements it through `core::TypesProvider`.

In Lua: the module `haylen.types` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `add(definition: struct<Definition>, accessors: object<TypeAccessors>)` | `u32` | `frame` | `invalid`, `unsupported` | Registers a type for the engine that runs, whose properties and methods the accessors read, write and call, and returns its id. The type lasts as long as the engine. |
| `find(name: string)` | `u32` | `frame` | `notFound` | Finds a registered type by its name, such as `Camera2D` or `maps.MapView`. |
| `findProperty(type: u32, name: string)` | `u32` | `frame` | `notFound` | Finds a property of a type or of one of its bases once, so later reads and writes name it by its id without looking it up. |
| `findMethod(type: u32, name: string)` | `u32` | `frame` | `notFound` | Finds a method of a type or of one of its bases once. |
| `read(target: instance, property: u32)` | `variant` | `frame` | `invalid`, `notFound`, `stale` | Reads a property of an object, whose text stays valid until the next call of the service. |
| `write(target: instance, property: u32, value: variant)` | Nothing | `frame` | `invalid`, `notFound`, `stale` | Writes a property of an object. The object that an event delivery hands out is read-only. |
| `invoke(target: instance, method: u32, arguments: list<variant>)` | `variant` | `frame` | `invalid`, `notFound`, `stale`, `failed` | Calls a method of an object, whose result text stays valid until the next call of the service. |

#### The enum `Types.Category` of core

What a type describes.

| Value | Description |
| --- | --- |
| `object` | Something that lives in the app, such as a camera. |
| `event` | Something that the event bus publishes, such as a resized window. |

#### The enum `Types.Kind` of core

The kind of the values of a property.

| Value | Description |
| --- | --- |
| `bool` | A boolean. |
| `integer` | A whole number. |
| `number` | A number with a fraction. |
| `string` | A text. |
| `vec2` | A 2D vector. |
| `vec3` | A 3D vector. |
| `vec4` | A 4D vector. |
| `quat` | A rotation. |
| `color` | A color. |
| `list` | A list of values in order. |
| `map` | Values by text keys. |
| `dvec3` | A 3D point in 64 bits. |

#### The enum `Types.Access` of core

Whether tools write a property.

| Value | Description |
| --- | --- |
| `readWrite` | Tools read and write the property. |
| `readOnly` | Tools only read the property. |

#### The enum `Types.Mark` of core

What tools do with a property.

| Value | Description |
| --- | --- |
| `serialize` | Save it with the object. |
| `animate` | Animate it with tweens and tracks. |
| `inspect` | Show it in the inspector. |
| `asset` | The text of the property names an asset of the package, which a serializer saves as the reference `id:<id>` of an asset that has an id. |

#### The struct `Types.Range` of core

The values that a number property takes, which an editor offers as a slider. A range whose ends are both 0 is no range, and a step of 0 takes any value between the ends.

| Field | Type | Description |
| --- | --- | --- |
| `minimum` | `f64` | The smallest value. |
| `maximum` | `f64` | The largest value. |
| `step` | `f64` | The step between two values. |

#### The struct `Types.Property` of core

A property of a type.

| Field | Type | Description |
| --- | --- | --- |
| `name` | `string` | The name of the property, in `camelCase`. |
| `kind` | `enum<Kind>` | The kind of its values. |
| `access` | `enum<Access>` | Whether tools write it. |
| `marks` | `list<enum<Mark>>` | What tools do with it. |
| `unit` | `string` | The unit that people read next to the value, such as `meters`, or an empty text. |
| `range` | `struct<Range>` | The values that a number property takes. |
| `defaultValue` | `variant` | The value that a new object of the type starts with, or null for a property without one. |
| `group` | `string` | The group of properties that tools show it in, such as `Physics`, or an empty text. |
| `hint` | `string` | The sentence that tools show next to the property, such as a tooltip, or an empty text. |

#### The struct `Types.Method` of core

A method of a type that the console calls.

| Field | Type | Description |
| --- | --- | --- |
| `name` | `string` | The name of the method, in `camelCase`. |
| `arity` | `u32` | The number of arguments it takes. |

#### The struct `Types.Definition` of core

Everything that a type declares when it registers.

| Field | Type | Description |
| --- | --- | --- |
| `name` | `string` | The name of the type, in `PascalCase` and qualified by the id of the plugin with a dot, such as `maps.MapView`. |
| `category` | `enum<Category>` | What the type describes. |
| `properties` | `list<struct<Property>>` | The properties of the type. |
| `methods` | `list<struct<Method>>` | The methods of the type. |

### `haylen.core.Events`

A singleton service. The event bus of the engine: plugins hear the events of the engine, of other plugins and of the app by the ids of their types, with owners and priorities, and publish the events of their own types. One listener that fails keeps no other from hearing the event. The C++ layer calls it through `core::EventsClient` and implements it through `core::EventsProvider`.

In Lua: the module `haylen.events` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `listen(type: u32, listener: callback<Delivery>, options: struct<ListenOptions>)` | Nothing | `frame` | `invalid`, `stale`, `unsupported` | Listens to the events of a registered event type, delivered on the frame thread. |
| `emit(event: instance, channel: string)` | `bool` | `frame` | `invalid` | Delivers an event of a type that a plugin registered right away. |
| `consume()` | Nothing | `frame` | `invalid` | Consumes the event that reaches the listener that calls it, so the listeners after it skip it. |

#### The struct `Events.Delivery` of core

An event that reaches a listener, valid while the listener runs.

| Field | Type | Description |
| --- | --- | --- |
| `event` | `instance` | The value of the event, whose fields the service `Types` reads. |
| `channel` | `string` | The channel the event was published on, or an empty text. |

#### The struct `Events.ListenOptions` of core

How a listener hears an event.

| Field | Type | Description |
| --- | --- | --- |
| `owner` | `owner` | The owner whose end removes the listener, or 0 for a listener that lasts as long as the engine. |
| `priority` | `i32` | The order among the listeners, the highest first, such as `EventBus::kBeforeApp` for a listener that acts before the app. |
| `channel` | `string` | The channel the listener hears, or an empty text for every channel. |

### `haylen.core.Jobs`

A singleton service. The job system of the engine, which runs the work of plugins on the task pool and the I/O pool, one job after another on serial queues and after the jobs it names, so a plugin never makes threads of its own for engine work. A job is an asynchronous operation: its completion reaches the frame thread once, and its handle cancels it. The C++ layer calls it through `core::JobsClient` and implements it through `core::JobsProvider`.

In Lua: Lua never runs on the pools of the job system, so scripts spread long work over frames with the coroutines of `haylen.jobs`.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `schedule(work: callback<Run>, options: struct<Options>)` | `handle<Job>` | `frame` | `invalid`, `stale`, `unsupported` | Runs work on a pool, which never runs on the frame thread except on the web, where one thread runs every job. The work of a job is released on the frame thread once the job ended. |
| `fail(message: string)` | Nothing | `worker` | `invalid` | Fails the job whose work calls it, with the sentence of the failure, which its completion receives. |
| `cancel(job: handle<Job>)` | Nothing | `frame` | `stale` | Cancels a job that has not started, whose completion then receives `cancelled`. A job that started runs to its end. |
| `createQueue(options: struct<QueueOptions>)` | `handle<Queue>` | `frame` | `unsupported` | Makes a serial queue, which runs its jobs one at a time in the order they were scheduled. |
| `destroyQueue(queue: handle<Queue>)` | Nothing | `frame` | `stale` | Lets a serial queue go once its jobs ended. |

#### The enum `Jobs.Pool` of core

The pool of a job.

| Value | Description |
| --- | --- |
| `task` | The task pool, for work of the processor. |
| `io` | The I/O pool, for work that blocks, such as reading files. |

#### The enum `Jobs.Outcome` of core

How a job ended.

| Value | Description |
| --- | --- |
| `completed` | The work ran and returned. |
| `failed` | The work failed, with the sentence of the failure. |
| `cancelled` | The job never ran, since it was cancelled or its owner ended first. |

#### The struct `Jobs.Run` of core

What the work of a job receives on the thread of its pool.

| Field | Type | Description |
| --- | --- | --- |
| `job` | `handle<Job>` | The handle of the job. |

#### The struct `Jobs.Completion` of core

How a job ended, which its completion receives on the frame thread.

| Field | Type | Description |
| --- | --- | --- |
| `job` | `handle<Job>` | The handle of the job. |
| `outcome` | `enum<Outcome>` | How it ended. |
| `message` | `string` | The sentence of a failure, or an empty text. |

#### The struct `Jobs.Options` of core

How a job runs.

| Field | Type | Description |
| --- | --- | --- |
| `pool` | `enum<Pool>` | The pool that runs it, unless it runs on a queue. |
| `queue` | `handle<Queue>` | The serial queue that runs it after the jobs posted to the queue before it, or 0. |
| `after` | `list<handle<Job>>` | The jobs that must end, in any way, before it starts. |
| `owner` | `owner` | The owner whose end cancels the job before it starts and drops its completion, or 0. |
| `completion` | `callback<Completion>` | The callback that receives how the job ended on the frame thread, or an empty callback. |

#### The struct `Jobs.QueueOptions` of core

How a serial queue runs its jobs.

| Field | Type | Description |
| --- | --- | --- |
| `pool` | `enum<Pool>` | The pool that runs the jobs of the queue, one at a time. |

### `haylen.core.Executor`

A singleton service. The threads that run the jobs of every engine of the process, which a plugin of the process provides where a platform or an app keeps pools of threads of its own, such as a console that gives each kind of work cores of its own. The job system of each engine keeps its queues, the order of its jobs and their cancellation, and hands the executor one turn of a pool at a time, in which a thread of the pool runs the next job that waits there. The C++ layer calls it through `core::ExecutorClient` and implements it through `core::ExecutorProvider`.

Without a provider: The job system of each engine runs its jobs on threads of its own: a task worker for each processor, which start with the engine, and I/O workers, which start as their jobs need them.

In Lua: Lua never runs on the threads of the pools, and the executor serves the process before any script runs.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `getWorkerCount(pool: enum<Jobs.Pool>)` | `u32` | `any` | None | Returns how many threads run the turns of a pool at once, which the job system splits parallel work by. |
| `post(pool: enum<Jobs.Pool>, turn: callback<Turn>)` | Nothing | `any` | `failed`, `unsupported` | Runs a turn of a pool on one of its threads. The executor invokes the turn once on that thread and releases it there after the invocation returns, or releases it without invoking it once the executor stops, and the job system that posted it waits for that release before it stops, so the executor runs or releases every turn it took. A post that fails takes no turn, which stays with the caller. |

#### The struct `Executor.Turn` of core

What a turn of a pool receives on the thread of the executor that runs it.

| Field | Type | Description |
| --- | --- | --- |
| `pool` | `enum<Jobs.Pool>` | The pool whose next job the turn runs. |

### `haylen.core.ErrorScreens`

A registry service. The screens that plugins add, which show the error that stopped the app in place of the screen that the engine draws. The screen added last shows each error, the screen of the engine shows while no plugin added one, and it shows in place of a screen whose function fails, with the failure in the log. A screen hears the input of the player through `haylen.input.Filters` and copies the report through `haylen.platform.Clipboard`. The C++ layer calls it through `core::ErrorScreensClient` and implements it through `core::ErrorScreensProvider`.

In Lua: The screen shows once an error stopped the scripts of the app, so no script draws it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `add(screen: object<ErrorScreen>, owner: owner)` | `handle<ErrorScreen>` | `frame` | `stale` | Adds a screen under an owner, whose end removes it. It shows the next error, and the error that shows while it comes keeps its screen. |
| `remove(screen: handle<ErrorScreen>)` | Nothing | `frame` | `stale` | Removes a screen. A screen that shows hides first, and the screen added before it, or the screen of the engine, shows in its place. |
| `perform(action: enum<Action>)` | Nothing | `frame` | `unsupported` | Does what the person asked on the screen that shows. Fails with `unsupported` while no error shows, for `back` in an app that does not recover from its errors and for `close` in an app that no other app launched. |

#### The enum `ErrorScreens.Action` of core

What the person asks of the app that stopped.

| Value | Description |
| --- | --- |
| `restart` | Starts the app again. |
| `back` | Goes back to an app that recovers from its errors, whose listeners of `appRecovered` run first. |
| `close` | Closes an app that another app launched, which starts again. |

### `haylen.core.Frames`

A singleton service. The frames of the engine: the requests of frames of an app that redraws on change, the completeness of the frame that draws, and the markers of the frame, which any thread reads, such as the profiler of a GPU that names its captures by frame. The C++ layer calls it through `core::FramesClient` and implements it through `core::FramesProvider`.

In Lua: the module `haylen.window` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `requestFrame(target: owner)` | Nothing | `frame` | `stale` | Asks an app that redraws on change for the next frame for an owner whose drawing moves by itself. The owner asks again in every frame while what it shows moves, and a request whose owner ended before the next frame lapses. |
| `requestFrameAfter(target: owner, seconds: f64)` | Nothing | `frame` | `invalid`, `stale` | Asks an app that redraws on change for the frame that comes once the seconds passed, for an owner whose drawing changes at a known moment, such as a caret that blinks, so the frames between draw nothing. An owner holds one such request, at the earliest moment it asked for, which lapses once the frame comes or the owner ends. The seconds count only while the app could draw. |
| `markIncomplete()` | Nothing | `frame` | None | Marks the frame that draws as incomplete, from a hook of a stage that draws, so the platform keeps showing its splash screen and an app that redraws on change draws the next frame. |
| `getMarker()` | `struct<Marker>` | `any` | None | Returns where the engine is in its frames. |

#### The struct `Frames.Marker` of core

Where the engine is in its frames.

| Field | Type | Description |
| --- | --- | --- |
| `frame` | `u64` | The number of the frame that runs, or of the last one that ran, from 1. |
| `stage` | `name` | The stage that runs now, or 0 between frames. |
| `drawn` | `u64` | The number of the last frame that drew. |

### `haylen.core.Profiler`

A singleton service. The profiler of the frame thread, whose zones the statistics of the engine show and whose sinks receive every zone that closes, such as a profiler of a plugin that sends them to a tool. The C++ layer calls it through `core::ProfilerClient` and implements it through `core::ProfilerProvider`.

In Lua: the module `haylen.debug` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `beginZone(name: string)` | Nothing | `frame` | `failed` | Opens a zone of the frame thread inside the zone that is open. |
| `endZone()` | Nothing | `frame` | `invalid` | Closes the zone that `beginZone` opened last. |
| `addSink(sink: callback<Zone>, options: struct<SinkOptions>)` | Nothing | `frame` | `invalid`, `stale`, `unsupported` | Adds a sink that receives every zone that closes on the frame thread, of the engine, the scripts and the plugins. |

#### The struct `Profiler.Zone` of core

A zone that closed.

| Field | Type | Description |
| --- | --- | --- |
| `name` | `string` | The name of the zone, such as `update`. |
| `depth` | `u32` | How many zones it closed inside, 0 for a zone of the frame. |
| `start` | `f64` | When it opened, in seconds of the steady clock. |
| `seconds` | `f64` | How long it lasted. |

#### The struct `Profiler.SinkOptions` of core

How a sink receives the zones.

| Field | Type | Description |
| --- | --- | --- |
| `owner` | `owner` | The owner whose end removes the sink, or 0 for a sink that lasts as long as the engine. |

### `haylen.core.StartHolds`

A singleton service. The holds of the start of the app: while a hold lasts, the engine and its plugins run frames and the app waits, such as while the content that it needs downloads or a plugin signs in, and the app starts in the first frame after the last hold ends. The C++ layer calls it through `core::StartHoldsClient` and implements it through `core::StartHoldsProvider`.

In Lua: The holds of the start of an app end before its Lua runs.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `hold(options: struct<Options>)` | Nothing | `frame` | `invalid`, `stale`, `unsupported` | Keeps the app from starting until the owner ends or the bound passes. |

#### The struct `StartHolds.Options` of core

How a hold keeps the start of the app.

| Field | Type | Description |
| --- | --- | --- |
| `owner` | `owner` | The owner whose end ends the hold. |
| `seconds` | `f64` | The longest the hold keeps the start, after which the log names its reason and the app starts, or 0 for a hold without a bound. |
| `reason` | `string` | What the hold waits for, in a sentence that the log shows when the bound passes. |

### `haylen.core.Snapshots`

A registry service. The parts of the state of a simulation, which a network model, a replay or a tool saves at every step, takes back to a step it saved and compares between machines by the hash of each part. The engine plays no step itself: whoever runs the simulation names the steps. While it plays steps again after a restore, it marks the snapshots as resimulating, so the effects that cannot be taken back, such as sounds, do not repeat. The C++ layer calls it through `core::SnapshotsClient` and implements it through `core::SnapshotsProvider`.

In Lua: the module `haylen.snapshots` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `add(name: string, part: object<SnapshotPart>, owner: owner)` | `handle<SnapshotPart>` | `frame` | `invalid`, `stale` | Adds a part under a name and an owner, whose end removes it. Every part that a step saved must still be there when the snapshots take the step back. |
| `remove(part: handle<SnapshotPart>)` | Nothing | `frame` | `stale` | Removes a part, so the snapshots no longer save it. |
| `save(step: u64)` | `u64` | `frame` | `invalid`, `failed` | Saves every part as the state of a step, in place of what the snapshots kept for the same step, and answers the hash of the whole state, which joins the hashes of the parts in the order of their names. |
| `restore(step: u64)` | Nothing | `frame` | `notFound`, `invalid`, `failed` | Takes every part back to the state that it saved for a step. It fails with `invalid` while a part that was added after the step holds no state of it. |
| `discard(before: u64)` | Nothing | `frame` | `failed` | Forgets the states of the steps before one, such as the steps that every player confirmed, in the snapshots and in every part. |
| `getHash(step: u64)` | `u64` | `frame` | `notFound` | Returns the hash of the whole state that the snapshots saved for a step. |
| `getHashes(step: u64, hashes: sink<PartHash>)` | Nothing | `frame` | `notFound` | Writes the hash of every part that the snapshots saved for a step, in the order of their names, which a model sends to another machine to find the parts that differ. |
| `setResimulating(value: bool)` | Nothing | `frame` | `failed` | Marks whether the steps that run now play again steps that already ran once, from a restore until the simulation caught up, so the effects that cannot be taken back, such as sounds, do not repeat. A change publishes `ResimulationChanged` on the event bus. |
| `isResimulating()` | `bool` | `frame` | None | Returns whether the steps that run now play again steps that already ran once, which a plugin that plays effects reads before it starts one. |
| `setSimulating(value: bool)` | Nothing | `frame` | None | Marks whether the code that runs now is a step of the simulation, from its start to its end, so the checks of development tell where that code reads what differs between machines, such as the clock of the system or a random generator that no snapshot holds. |
| `isSimulating()` | `bool` | `frame` | None | Returns whether the code that runs now is a step of the simulation, which a plugin reads before it hands out what differs between machines. |

#### The struct `Snapshots.PartHash` of core

The hash of one part in a step.

| Field | Type | Description |
| --- | --- | --- |
| `name` | `string` | The name of the part. |
| `hash` | `u64` | The hash of the state of the part in the step. |

### `haylen.core.Embedding`

A singleton service. The player of the process, which a platform runtime drives: it runs the launch phases, plays the package that the command line names or the bundled one, replaces the running app whenever a package restarts it, launches and returns from other apps, and plays one frame whenever the runtime asks. Every runtime of the engine and of a port calls it, and the events and the state of the platform reach the engine through the services of the platform. The C++ layer calls it through `core::EmbeddingClient` and implements it through `core::EmbeddingProvider`.

In Lua: The runtime of a platform drives the player, which makes and replaces the engines that run Lua, and a script launches another app with `haylen.launch`.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `launch(phase: enum<Phase>)` | `bool` | `frame` | None | Starts the plugins of the process and runs every launch phase up to this one that has not run, at the point of the platform that the phase names. Returns `false` once the process ends before its first app, because a plugin of the process asked for it or could not start, with the status of `getExitStatus`. |
| `create(options: struct<Options>)` | Nothing | `frame` | `invalid`, `unsupported` | Creates the player of the process for the arguments of its command line, the first one being the program, once the window of the runtime exists. |
| `start()` | Nothing | `frame` | `invalid` | Starts the first app once the window is open and its graphics device started. |
| `frame(seconds: f64)` | Nothing | `frame` | None | Plays one frame of the seconds since the last one, which delivers the events that the platform posted since then first. |
| `suspend()` | Nothing | `frame` | None | Pauses the app that plays because the embedder asks for it, such as the pause of a web editor. The app keeps its last frame on screen, and the engine sees it as suspended until `resume`. The background of the system reaches the engine as the `suspended` event of `haylen.platform.EventQueue` instead. |
| `resume()` | Nothing | `frame` | None | Resumes the app that `suspend` paused. |
| `destroy()` | Nothing | `frame` | None | Ends the app that plays and the player as the window closes. |
| `shutdown()` | Nothing | `frame` | None | Stops the plugins of the process in reverse order, where the platform reports the end of the process. |
| `listen(listener: callback<Report>, options: struct<ListenOptions>)` | Nothing | `frame` | `invalid`, `unsupported` | Hands the listener every report of the player on the frame thread, from now on until its owner ends. |
| `getExitStatus()` | `i32` | `any` | None | Returns the status that the last app quit with, or 1 when the engine could not start, which the process exits with. |

#### The enum `Embedding.ReportKind` of core

What the player reports about the app that plays.

| Value | Description |
| --- | --- |
| `started` | The engine of the app started, and the app runs or shows the error of its start. |
| `startFailed` | The engine of the app could not start, so no app runs. |
| `stopped` | The app stopped and its engine is gone. |
| `frameFinished` | The player finished a frame of the app, which it plays whether or not the frame drew. |
| `deviceChanged` | Another GPU device draws the app that plays, since the one before it was lost, or none does until the platform starts one, so nothing may use the device before it. |

#### The enum `Embedding.Phase` of core

A launch phase of the process.

| Value | Description |
| --- | --- |
| `early` | Before anything else, as the process starts. |
| `platform` | Once the application object of the platform exists. |
| `ready` | Right before the first engine starts. |

#### The struct `Embedding.Options` of core

How the player of the process starts, and what the runtime that drives it allows.

| Field | Type | Description |
| --- | --- | --- |
| `arguments` | `list<string>` | The arguments of the command line, the program first. |
| `audioDevice` | `bool` | Whether the audio library of the engine plays through the audio device of the system while no runtime or plugin provides `haylen.audio.Output`, as it does on every platform of the engine, while the mixer of a runtime without either keeps time without sound. |
| `keepsWindowAfterFailure` | `bool` | Whether the window stays on the error screen after a failure that no app recovers from, such as a GPU that keeps no device, as the page of a browser does, instead of closing with the exit status 1. |
| `overlaysEveryPackage` | `bool` | Whether every package that plays takes an overlay whose files the embedder replaces one by one, as the page of a web editor does. |
| `canHaltFrames` | `bool` | Whether the Lua debugger may hold the frame thread inside a frame while it halts the app, which a page of a browser, whose one thread delivers every message, never allows. |

#### The struct `Embedding.Report` of core

What the player tells the embedder about the app that plays. The empty screen of a player that the embedder stopped reports no start and no stop, while every frame reports its end.

| Field | Type | Description |
| --- | --- | --- |
| `kind` | `enum<ReportKind>` | What happened. |
| `failure` | `string` | The error record of the failure as JSON for `startFailed`, and empty for the other kinds. |

#### The struct `Embedding.ListenOptions` of core

How a listener hears the reports.

| Field | Type | Description |
| --- | --- | --- |
| `owner` | `owner` | The owner whose end removes the listener, or 0 for a listener that lasts as long as the process. |

### `haylen.core.BackgroundTasks`

A registry service. The tasks that the system runs the app for in the background, such as a refresh that `BGTaskScheduler` of Apple platforms or WorkManager of Android scheduled. The plugin that scheduled a task adds it once the system wakes the app for it. Each task holds the engine for the reason `backgroundTask` until it ends, so an engine starts without a window for it when none runs and runs `source/background.lua` where the app has it, and the app hears `backgroundTaskStarted` and `backgroundTaskEnded`. A task ends when the app finishes it, when its seconds pass, which ends it as a failure before the system stops the app, when its plugin removes it because the system took its time back, or when its owner ends. The C++ layer calls it through `core::BackgroundTasksClient` and implements it through `core::BackgroundTasksProvider`.

In Lua: the module `haylen` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `add(task: object<BackgroundTask>, description: struct<Description>, owner: owner)` | `handle<BackgroundTask>` | `any` | `invalid`, `stale`, `unsupported` | Starts a task under an owner, whose end expires it, and holds the engine for it. |
| `remove(task: handle<BackgroundTask>)` | Nothing | `any` | `stale` | Ends a task whose time the system took back before the app finished it, such as from the expiration handler of `BGTask` or the stop of a worker of WorkManager, which the app hears as a task that expired. The system ended the task itself, so the task hears no finish. |

#### The struct `BackgroundTasks.Description` of core

What a background task is.

| Field | Type | Description |
| --- | --- | --- |
| `name` | `string` | The name that the system knows the task by, such as the identifier of a `BGTaskRequest` or the unique name of a work of WorkManager, which the app reads. |
| `seconds` | `f32` | The seconds that the system gives the task, as its platform tells or documents, above 0. |

### `haylen.core.StageHooks`

A registry service. The hooks that plugins add to the stages of the frame while the app runs, such as the hooks of scripts, which run among the hooks that the definitions of plugins declare, placed by the same `before` and `after`. A hook runs from the next run of its stage on, and a hook that leaves runs no more, also within the run of its stage. The C++ layer calls it through `core::StageHooksClient` and implements it through `core::StageHooksProvider`.

In Lua: the module `haylen.stages` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `add(stage: string, placement: struct<Placement>, hook: object<StageHook>, owner: owner)` | `handle<StageHook>` | `frame` | `invalid`, `stale`, `unsupported` | Adds a hook to a stage under an owner, whose end removes it. Fails with `invalid` for a stage that the frame does not have and for a placement that contradicts the order of the other hooks of the stage, with a sentence that names the plugins. |
| `remove(hook: handle<StageHook>)` | Nothing | `frame` | `stale` | Removes a hook, which runs no more. |

#### The struct `StageHooks.Placement` of core

Where a hook runs among the other hooks of its stage.

| Field | Type | Description |
| --- | --- | --- |
| `plugin` | `string` | The id of the plugin that the hook belongs to, which the `before` and `after` of other hooks name, such as `haylen.lua` for the hooks of scripts. |
| `before` | `list<string>` | The ids of the plugins whose hooks of the stage run after this hook. |
| `after` | `list<string>` | The ids of the plugins whose hooks of the stage run before this hook. |

### `haylen.core.Applications`

A registry service. The kinds of apps that the language runtimes of the process run, such as an app of C# or of a small language of a plugin, which the kernel keeps. The `kind` of `haylen.json` names the kind of an app, and the player makes the application of an app whose kind a runtime added here, while the kinds `lua` and `cpp` are the applications that the program of the process makes itself. The C++ layer calls it through `core::ApplicationsClient` and implements it through `core::ApplicationsProvider`.

In Lua: A language runtime is a plugin of the process that adds its kind before any app starts, so scripts, which run inside an app of a kind, never add one.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `add(description: struct<Description>, application: object<Application>, owner: owner)` | `handle<Application>` | `frame` | `invalid`, `stale`, `unsupported` | Adds the kind of the apps that a language runtime runs, under an owner whose end removes it, from the next app that the player starts on. Fails with `invalid` for a kind that is no name of lowercase letters and digits that starts with a letter, for `lua` and `cpp`, for a kind that another runtime added, for an entry that lies in no folder inside `source` of the package, and for a code that is no suffix of letters and digits after a dot or that is the suffix of the entry. |
| `remove(application: handle<Application>)` | Nothing | `frame` | `stale` | Removes a kind of apps, so the apps of the kind that start from then on fail with a sentence that names it, while an app of the kind that runs keeps its application until it stops. |

#### The struct `Applications.Description` of core

What a kind of apps is.

| Field | Type | Description |
| --- | --- | --- |
| `kind` | `string` | The kind of the apps, as `kind` of their `haylen.json` names it, such as `csharp`. |
| `entry` | `string` | The path of the entry of each app in its package as the developer writes it, such as `source/tiny/main.tiny`, whose bytes `Application.start` receives. The changed files of the folder of the entry reach `Application.reload` in development. |
| `code` | `string` | The suffix of the files that the compiler of the runtime writes in place of the sources of an app, such as `.tinyc`, or empty for a runtime without a compiler. The engine starts the entry with this suffix, such as `source/tiny/main.tinyc`, when the package holds it, and a protected release holds such files as compiled code. |

## The context debug

The debug tools of the app, which the built-in plugin `haylen.debug` provides: the debug drawings over every canvas and view, the monitors that the statistics graph, the developer console with its commands, the inspector of values and the windows of the debug tools.

The Lua modules that bind the context through its clients, whose names follow the verbs of the Lua API: `haylen.debug`.

#### The enum `DrawingDestination` of debug

The kind of the canvas or view that a debug drawing draws into, which a drawer reads to draw only where it belongs, such as the shapes of a world never on the screen.

| Value | Description |
| --- | --- |
| `world` | A canvas of a world of 2D, in the coordinates of the world. |
| `screen` | The screen, in design units. |
| `target` | A render target, in its pixels. |
| `view` | A view of 3D, in meters, whose lines keep their thickness in points of the screen at every distance. |

### `haylen.debug.DebugDraw`

An interface. Where a debug drawing draws, which knows no dimension: the canvas or view that is open, in its own coordinates, where a renderer of 2D reads `x` and `y` and a renderer of 3D reads every axis. Each renderer implements it for what it draws into, and the drawings hand it to every drawer of a drawing that is on. The C++ layer calls it through `debug::DebugDrawClient` and implements it through `debug::DebugDrawProvider`.

In Lua: the module `haylen.debug` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `getDestination()` | `enum<DrawingDestination>` | `frame` | None | Returns the kind of the canvas or view that the drawing draws into. |
| `getUnitSize()` | `f32` | `frame` | None | Returns the length in the coordinates of the destination of one unit of what shows it, a design unit of the screen or a pixel of a target, so lines keep their thickness at any zoom. |
| `drawLine(from: vec3, to: vec3, thickness: f32, color: color)` | Nothing | `frame` | None | Draws a line. |
| `drawPolyline(points: list<vec3>, thickness: f32, color: color)` | Nothing | `frame` | None | Draws the lines between the points in order. |
| `drawOutline(points: list<vec3>, thickness: f32, color: color)` | Nothing | `frame` | None | Draws the lines between the points in order and back to the first, such as the outline of a shape. |
| `drawCircle(center: vec3, radius: f32, color: color)` | Nothing | `frame` | None | Draws a filled circle. |
| `drawRing(center: vec3, radius: f32, thickness: f32, color: color)` | Nothing | `frame` | None | Draws the outline of a circle. |
| `drawArc(center: vec3, radius: f32, thickness: f32, startAngle: f32, endAngle: f32, color: color)` | Nothing | `frame` | None | Draws the part of a ring from one angle to the other, in radians, in the plane where the ring draws. |
| `drawText(position: vec3, text: string, size: f32, color: color)` | Nothing | `frame` | None | Draws a label of text at a point: in a canvas of 2D at the point in its coordinates, and in a view of 3D over the screen above the point in the world, where surfaces never hide it. |
| `setDepthTest(enabled: bool)` | Nothing | `frame` | None | Sets whether what the drawer draws after the call hides behind the surfaces of a view of 3D, which starts on for every drawer. A canvas of 2D draws over everything it holds and ignores it. |

### `haylen.debug.Drawer`

An interface. A part of a debug drawing, such as the shapes of the physics worlds, which draws while its drawing is on. The C++ layer calls it through `debug::DrawerClient` and implements it through `debug::DrawerProvider`.

In Lua: the module `haylen.plugins` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `draw(target: object<DebugDraw>)` | Nothing | `frame` | `failed` | Draws into the debug drawing of the canvas or view that is about to close. |

### `haylen.debug.Monitor`

An interface. A value that the statistics sample once per frame and show with a graph of its recent history, such as the number of enemies or the size of a queue. The C++ layer calls it through `debug::MonitorClient` and implements it through `debug::MonitorProvider`.

In Lua: the module `haylen.debug` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `sample()` | `f64` | `frame` | `failed` | Returns the value of this frame. |

### `haylen.debug.ConsoleCommand`

An interface. The handler of a command of the developer console. The C++ layer calls it through `debug::ConsoleCommandClient` and implements it through `debug::ConsoleCommandProvider`.

In Lua: the module `haylen.debug` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `run(arguments: string)` | `string` | `frame` | `invalid`, `failed` | Runs the command with the arguments that the console checked and converted, and returns the text that the console prints. A failure fails the command with its message. |

### `haylen.debug.InspectorRoot`

An interface. A root of the inspector that a plugin adds, such as the values of the runtime of a language, which lists and edits the values under it by the keys of a path after the name of the root. The C++ layer calls it through `debug::InspectorRootClient` and implements it through `debug::InspectorRootProvider`.

In Lua: Scripts show their values through `debug.watch` under the root `watched`, and a root of a plugin serves the runtimes and plugins of other languages.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `summarize()` | `string` | `frame` | `failed` | Returns the short text that the list of the roots shows next to the name of the root, such as `3 objects`. |
| `list(path: string)` | `string` | `frame` | `invalid`, `failed` | Lists the values under a path inside the root. A path that leads nowhere fails with `invalid` and the sentence that says so. |
| `set(path: string, value: string)` | Nothing | `frame` | `invalid`, `failed` | Sets the value at a path inside the root from text. A path that leads nowhere or a text that the value cannot take fails with `invalid` and the sentence that says so. |
| `highlight(path: string)` | Nothing | `frame` | None | Shows on the screen the value at a path inside the root, which the person selected in the inspector, until another path follows, such as the box of an object of the scene. A root whose values show nowhere does nothing. |

### `haylen.debug.Window`

An interface. A window of the debug tools, which shows in the debug layer of the UI, over every other layer, with the look of the debug theme, a title bar that moves it and closes it and a body that scrolls. The window gives the nodes of its body as the trees of `haylen.ui` and hears what they report. The C++ layer calls it through `debug::WindowClient` and implements it through `debug::WindowProvider`.

In Lua: the module `haylen.debug` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `getTitle()` | `string` | `frame` | None | Returns the title of the window. |
| `isShown()` | `bool` | `frame` | None | Returns whether the window shows in this frame. |
| `getRevision()` | `u64` | `frame` | None | Returns the revision of the body, which grows whenever the body changes, so the window builds its nodes again only then, and the nodes of the same ids keep what the person did to them, such as the place of a scroll. |
| `getBody()` | `string` | `frame` | `failed` | Returns the nodes of the body. |
| `hear(node: string, event: string)` | Nothing | `frame` | `failed` | Hears an event that a node of the body reported, such as the `click` of a button. |
| `close()` | Nothing | `frame` | None | Hears that the person closed the window, which stops showing it. |

### `haylen.debug.Drawings`

A registry service. The debug drawings, which draw over every canvas and view of the app by name while they are on, such as `physics2d` for the bodies of the physics worlds of 2D, `bounds2d` for the outlines of the sprites and `navigation3d` for the navigation meshes of 3D. A drawing is on or off by its name, and the drawers that plugins add draw it. The C++ layer calls it through `debug::DrawingsClient` and implements it through `debug::DrawingsProvider`.

In Lua: the module `haylen.debug` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `add(name: string, drawer: object<Drawer>, owner: owner)` | `handle<Drawer>` | `frame` | `invalid`, `stale` | Adds a drawer to a drawing by name, which several drawers may share, under an owner whose end removes it. |
| `remove(drawer: handle<Drawer>)` | Nothing | `frame` | `stale` | Removes a drawer. |
| `enable(name: string)` | Nothing | `frame` | None | Turns a drawing on by its name. |
| `disable(name: string)` | Nothing | `frame` | None | Turns a drawing off by its name. |
| `isEnabled(name: string)` | `bool` | `frame` | None | Returns whether a drawing is on. |
| `toggle()` | Nothing | `frame` | None | Turns every drawing off while any is on, and otherwise turns on every drawing that has a drawer, as the key of the drawings does. |
| `draw(target: object<DebugDraw>)` | Nothing | `frame` | `failed` | Hands a debug drawing that a renderer opens, such as the one of a view of 3D, to every drawer of every drawing that is on, as the debug plugin does for each canvas of 2D, so a renderer of a plugin shows the drawings too. |
| `drawLabel(position: vec2, text: string, size: f32, color: color)` | Nothing | `frame` | None | Draws a label of text over the screen in the frame, which a renderer posts for each label of the debug drawing of a view that it projected onto the screen, so the debug plugin draws the labels over every canvas in the stage `haylen.stage.overlay` with the font of its windows. |

### `haylen.debug.InspectorRoots`

A registry service. The roots that plugins add to the inspector, which list after the roots of the scripts and before `objects`, and each of which takes the place of a root of the scripts with the same name while it lasts. The C++ layer calls it through `debug::InspectorRootsClient` and implements it through `debug::InspectorRootsProvider`.

In Lua: Scripts show their values through `debug.watch` under the root `watched`, and a root of a plugin serves the runtimes and plugins of other languages.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `add(name: string, root: object<InspectorRoot>, owner: owner)` | `handle<InspectorRoot>` | `frame` | `invalid`, `stale` | Adds a root under a name and an owner whose end removes it. |
| `remove(root: handle<InspectorRoot>)` | Nothing | `frame` | `stale` | Removes a root. |

### `haylen.debug.Monitors`

A registry service. The monitors that the statistics sample once per frame, at the end of the frame, and show by name with their history. The C++ layer calls it through `debug::MonitorsClient` and implements it through `debug::MonitorsProvider`.

In Lua: the module `haylen.debug` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `add(name: string, monitor: object<Monitor>, owner: owner)` | `handle<Monitor>` | `frame` | `invalid`, `stale` | Adds a monitor under a name, replacing the monitor of the same name, under an owner whose end removes it. |
| `remove(monitor: handle<Monitor>)` | Nothing | `frame` | `stale` | Removes a monitor. |

### `haylen.debug.ConsoleCommands`

A registry service. The commands of the developer console, which the console checks and converts the arguments of before their handlers run. The C++ layer calls it through `debug::ConsoleCommandsClient` and implements it through `debug::ConsoleCommandsProvider`.

In Lua: the module `haylen.debug` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `add(name: string, help: string, parameters: list<string>, command: object<ConsoleCommand>, owner: owner)` | `handle<ConsoleCommand>` | `frame` | `invalid`, `stale` | Adds a command under an owner whose end removes it, which takes the place of the command of the same name until it leaves, so the command that it replaced answers again. |
| `remove(command: handle<ConsoleCommand>)` | Nothing | `frame` | `stale` | Removes a command. |

### `haylen.debug.Console`

A singleton service. The developer console, which runs the commands of the engine, the plugins and the app from a line of text, such as `gold 50` or `say "Hello there"`, for the terminal of the development server, the web page and the app. The C++ layer calls it through `debug::ConsoleClient` and implements it through `debug::ConsoleProvider`.

In Lua: the module `haylen.debug` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `run(line: string)` | `struct<Result>` | `frame` | None | Runs one line and returns whether it worked and what it printed. |

#### The struct `Console.Result` of debug

What a line of the console did.

| Field | Type | Description |
| --- | --- | --- |
| `ok` | `bool` | Whether the command ran without failing. |
| `output` | `string` | The text that the command printed, or the sentence of its failure. |

### `haylen.debug.Inspector`

A singleton service. The inspector, which lists and edits the values of the scenes, the autoloads, the watched values, the globals, the selection and the native objects of the app by path, such as `scenes.1`, and shows them in its window, in development runs and wherever the setting `debug.console` of `haylen.json` turns it on. The C++ layer calls it through `debug::InspectorClient` and implements it through `debug::InspectorProvider`.

In Lua: the module `haylen.debug` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `setVisible(visible: bool)` | Nothing | `frame` | `unsupported` | Shows or hides the window of the inspector, which only development runs and the setting `debug.console` of `haylen.json` allow. |
| `isVisible()` | `bool` | `frame` | None | Returns whether the window of the inspector shows. |
| `list(path: string)` | `string` | `frame` | `invalid`, `unsupported` | Lists the values at a path, or the roots for an empty path. |
| `set(path: string, value: string)` | Nothing | `frame` | `invalid`, `unsupported` | Sets the value at a path from text, through the same setter as the scripts, which may refuse it. |

### `haylen.debug.Windows`

A registry service. The windows of the debug tools, such as the statistics and the inspector, which show in the debug layer of the UI in the order they were added. The C++ layer calls it through `debug::WindowsClient` and implements it through `debug::WindowsProvider`.

In Lua: the module `haylen.debug` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `add(window: object<Window>, owner: owner)` | `handle<Window>` | `frame` | `invalid`, `stale` | Adds a window under an owner whose end removes it. |
| `remove(window: handle<Window>)` | Nothing | `frame` | `stale` | Removes a window. |

## The context gpu

The GPU device of an app, which the built-in plugin `haylen.graphics` starts for the first graphics API of the order of the app that starts on the machine: the graphics API it draws through, the shader language it runs, what it can do and the tool that captures its frames, so a plugin of any language picks the code and the formats it hands the device, and the kinds of surface that a window gives a device to draw into.

#### The enum `Api` of gpu

A graphics API that a GPU device draws through. The device of the headless platform draws through none, and `port` is the API of the device that a port of the engine to another platform adds, since a build holds at most one port.

| Value | Description |
| --- | --- |
| `none` | No graphics API, such as a window that is not open for one. |
| `metal` | Metal. |
| `direct3D11` | Direct3D 11. |
| `direct3D12` | Direct3D 12. |
| `vulkan` | Vulkan. |
| `openGl` | OpenGL. |
| `openGlEs` | OpenGL ES. |
| `webGl2` | WebGL2. |
| `webGpu` | WebGPU. |
| `port` | The graphics API of the device of a port. |

#### The enum `SurfaceKind` of gpu

What the native handles of a surface that a GPU device draws into are.

| Value | Description |
| --- | --- |
| `metalLayer` | A `CAMetalLayer` in `layer`. |
| `win32` | An `HWND` in `window` and the `HINSTANCE` of the process in `display`. |
| `directComposition` | An `IDCompositionVisual` of DirectComposition in `layer`, which the composition of the `HWND` in `window` shows, with the `IDCompositionDevice2` that made the visual in `display`. The platform owns the composition, so it stacks the frames of the app with visuals of its own, such as the native views of plugins. The device sets the content and the transform of the visual, so the platform places it through the visual it adds it to, and only the devices of Direct3D draw into it. |
| `xlib` | An X11 `Window` in `window` and its `Display` in `display`. |
| `wayland` | A Wayland `wl_surface` in `window` and its `wl_display` in `display`. |
| `android` | An `ANativeWindow` in `window`. |
| `webCanvas` | The canvas of the page under the selector in `canvas`. |
| `gl` | The context of OpenGL, OpenGL ES or WebGL2 of the engine in `gl`, which owns the drawable and which only the runtimes of the engine make. |
| `port` | The native handles of the window of a port in `window` and `display`, which only the device of the port reads. |

#### The enum `Language` of gpu

The shader language that a GPU device runs, which picks the code of a program in a shader package. Every language but `glsl300es` and `none` reads storage buffers.

| Value | Description |
| --- | --- |
| `none` | No language, on the device of the headless platform, which runs no program. |
| `metalMacos` | The Metal shading language of macOS and Mac Catalyst. |
| `metalIos` | The Metal shading language of iOS, iPadOS, tvOS and visionOS devices. |
| `metalIosSimulator` | The Metal shading language of the simulators of iOS, iPadOS, tvOS and visionOS. |
| `hlsl5` | HLSL of shader model 5.0, which both devices of Direct3D run. |
| `dxil` | DXIL of shader model 6.1, which DXC signed and the device of Direct3D 12 runs where its driver has shader model 6.1. |
| `glsl430` | GLSL 4.30 of OpenGL. |
| `glsl300es` | GLSL ES 3.00 of OpenGL ES 3.0 and WebGL2, without storage buffers. |
| `glsl310es` | GLSL ES 3.10 of OpenGL ES 3.1 and later. |
| `wgsl` | WGSL of WebGPU. |
| `spirv` | SPIR-V of Vulkan. |
| `port` | The language of the device of a port, whose shader tool writes its code into the packages. |

#### The enum `CaptureTool` of gpu

The tool of a graphics API that records the commands of frames into a capture file, which its debugger opens.

| Value | Description |
| --- | --- |
| `none` | No capture tool, such as in a browser or on the headless platform. |
| `metalFrameCapture` | The frame capture of Metal, which writes a `.gputrace` document. |
| `renderDoc` | RenderDoc, which writes an `.rdc` file. |
| `pix` | PIX, which writes a `.wpix` file. |

#### The enum `Windowing` of gpu

The window system that a context of OpenGL or OpenGL ES of a GPU device belongs to, whose handles a runtime that shares the context takes.

| Value | Description |
| --- | --- |
| `none` | No context of OpenGL or OpenGL ES, as on the other graphics APIs. |
| `wgl` | WGL of Windows. |
| `glx` | GLX of X11. |
| `egl` | EGL, as on Android and Wayland. |

#### The enum `FrameKind` of gpu

The buffers of the platforms that hold frames on the GPU, which a device samples without a copy of their pixels, such as the frames of a camera, a decoder of video or a renderer of a plugin.

| Value | Description |
| --- | --- |
| `pixelBuffer` | A `CVPixelBufferRef` over an IOSurface of an Apple platform. |
| `ioSurface` | An `IOSurfaceRef` of an Apple platform, such as a surface that another process shares. |
| `hardwareBuffer` | An `AHardwareBuffer*` of Android. |
| `videoFrame` | The id of a `VideoFrame` of a web page that the web runtime of the engine holds. |
| `sharedHandle` | The NT handle of a shared texture of Direct3D 11 on Windows. |
| `dmaBuf` | The file descriptor of the first plane of a DMA-BUF on Linux. |

#### The enum `FrameFormat` of gpu

The pixel formats of the frames in buffers of the platform: colors of four bytes per pixel in one plane, or video in a luma plane and a chroma plane of half the width and height.

| Value | Description |
| --- | --- |
| `rgba8` | Red, green, blue and alpha, one byte each. |
| `bgra8` | Blue, green, red and alpha, one byte each. |
| `nv12` | Video of 8 bits, a byte of luma per pixel and the two bytes of the blue and red chroma of each block of two by two pixels. A buffer of Android of this format may hold its video in a layout of its driver, as the frames of a camera often do. |
| `p010` | Video of 10 bits in the high bits of 16, as `nv12` lays them out with two bytes for each value. |

#### The enum `ColorMatrix` of gpu

The colors of the primaries that the luma and chroma of a frame of video encode.

| Value | Description |
| --- | --- |
| `unknown` | The producer does not know the matrix, so the driver of the GPU picks the one of the buffer. Only a buffer of Android takes it for video. |
| `bt601` | The matrix of standard definition video, ITU-R BT.601. |
| `bt709` | The matrix of high definition video, ITU-R BT.709. |
| `bt2020` | The matrix of ultra high definition video, ITU-R BT.2020. |

#### The enum `ColorRange` of gpu

The span of the values of the luma and chroma of a frame of video.

| Value | Description |
| --- | --- |
| `unknown` | The producer does not know the range, so the driver of the GPU picks the one of the buffer. Only a buffer of Android takes it for video. |
| `video` | Luma from 16 to 235 and chroma from 16 to 240 in 8 bits, as video carries them. |
| `full` | Every value of their bits, as cameras often write them. |

#### The struct `PlatformFrame` of gpu

A frame in a buffer of the platform on the GPU, which the device samples without a copy of its pixels. The producer keeps the buffer as it is, and its fence open, until the engine tells that it let go of the frame.

| Field | Type | Description |
| --- | --- | --- |
| `kind` | `enum<FrameKind>` | The kind of the buffer. |
| `handle` | `u64` | The buffer, as its kind says. |
| `width` | `u32` | The width in pixels. |
| `height` | `u32` | The height in pixels. |
| `format` | `enum<FrameFormat>` | The pixel format of the buffer. |
| `matrix` | `enum<ColorMatrix>` | The matrix of the colors of a frame of video, which only a buffer of Android may leave `unknown`, while the colors of the other formats ignore it. |
| `range` | `enum<ColorRange>` | The range of the values of a frame of video, which only a buffer of Android may leave `unknown`, while the colors of the other formats ignore it. |
| `stride` | `u32` | The bytes from the start of one row of the first plane of a DMA-BUF to the start of the next, and 0 for the other kinds. |
| `offset` | `u32` | The bytes before the first pixel of the first plane of a DMA-BUF, and 0 for the other kinds. |
| `chromaHandle` | `i64` | The file descriptor of the chroma plane of a DMA-BUF of video, and -1 where it shares the file descriptor of `handle` and for the other kinds. |
| `chromaStride` | `u32` | The bytes from the start of one row of the chroma plane of a DMA-BUF of video to the start of the next, and 0 for the other kinds. |
| `chromaOffset` | `u32` | The bytes before the chroma plane of a DMA-BUF of video in its file, and 0 for the other kinds. |
| `modifier` | `u64` | The format modifier of the layout of a DMA-BUF, and 0 for linear rows and the other kinds. |
| `fence` | `i64` | What the GPU waits for before it reads the frame, -1 for a frame that its producer finished: a sync file descriptor of Android or Linux or the NT handle of a shared fence of Direct3D, which the producer closes once the engine let go of the frame. |
| `fenceValue` | `u64` | The value that a shared fence of Direct3D reaches once the frame is done, and 0 for the other fences. |

#### The struct `NativeHandles` of gpu

The objects of the graphics API that a GPU device draws with, as the API of the system takes them, such as a pointer or a handle, which a runtime that draws with the same GPU takes, such as the XR runtime of the system when it opens a session. A field that the graphics API of the device does not have is 0.

| Field | Type | Description |
| --- | --- | --- |
| `api` | `enum<Api>` | The graphics API of the handles. |
| `instance` | `u64` | The `VkInstance` of Vulkan. |
| `physicalDevice` | `u64` | The `VkPhysicalDevice` of Vulkan. |
| `device` | `u64` | The `VkDevice` of Vulkan, the `ID3D11Device` or the `ID3D12Device` of Direct3D, the `id<MTLDevice>` of Metal or the `WGPUDevice` of WebGPU. |
| `queue` | `u64` | The queue that the device submits its frames to: the `VkQueue` of Vulkan, the `ID3D12CommandQueue` of Direct3D 12 or the `id<MTLCommandQueue>` of Metal. |
| `queueFamily` | `u32` | The family of the queue of Vulkan. |
| `queueIndex` | `u32` | The index of the queue of Vulkan in its family. |
| `windowing` | `enum<Windowing>` | The window system of the context of OpenGL or OpenGL ES. |
| `display` | `u64` | The `HDC` of WGL, the `Display` of GLX or the `EGLDisplay` of EGL. |
| `config` | `u64` | The `GLXFBConfig` of GLX or the `EGLConfig` of EGL. |
| `context` | `u64` | The `HGLRC` of WGL, the `GLXContext` of GLX or the `EGLContext` of EGL. |
| `drawable` | `u64` | The `GLXDrawable` of GLX. |
| `visual` | `u64` | The id of the visual of X11 of GLX. |
| `adapter` | `u64` | The GPU of the device, on which a producer makes the buffers of the frames that the device imports: the LUID of the adapter of Windows of Direct3D and Vulkan, its `LowPart` in the low 32 bits and its `HighPart` in the high 32 bits, and the major number of the DRM render node of Vulkan on Linux in the high 32 bits with its minor number in the low 32 bits, or 0 where the device names none. |

### `haylen.gpu.DeviceRequester`

An interface. Asks the GPU device for what its plugin needs before the device starts, such as the extensions of Vulkan that an upscaler records with, the adapter that an XR runtime composes on or a library that hooks the graphics API, and hears how the device started. The platform asks it before it creates the device of each graphics API that it tries, on the frame thread, and a plugin may load what it needs then, since its request runs right before the device. The engine lets the requester go once with `release`, and no call reaches it after that. The C++ layer calls it through `gpu::DeviceRequesterClient` and implements it through `gpu::DeviceRequesterProvider`.

In Lua: A device starts before any script of the app runs, so only plugins of C and C++ ask for what it needs.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `request(api: enum<Api>, items: sink<Item>)` | `struct<Request>` | `frame` | `failed` | Answers what the requester asks of the device of a graphics API, writing the items of its request into the sink. |
| `answer(api: enum<Api>, outcome: enum<Outcome>, reason: string)` | Nothing | `frame` | `failed` | Tells the requester how the device of a graphics API that it asked something of started. |
| `createVulkanInstance(options: struct<VulkanInstanceOptions>)` | `struct<Made>` | `frame` | `failed`, `unsupported` | Makes the Vulkan instance of the device, for a request that makes the objects of Vulkan. |
| `getVulkanPhysicalDevice(instance: u64)` | `u64` | `frame` | `failed` | Names the GPU that the Vulkan device draws with, for a request that makes the objects of Vulkan. |
| `createVulkanDevice(options: struct<VulkanDeviceOptions>)` | `struct<Made>` | `frame` | `failed`, `unsupported` | Makes the Vulkan device, for a request that makes the objects of Vulkan. |
| `release()` | Nothing | `frame` | None | Lets the requester go once it was removed and no device starts with its request anymore. |

#### The enum `DeviceRequester.ItemKind` of gpu

What an item of a request names.

| Value | Description |
| --- | --- |
| `library` | A library that the platform loads before it makes the device, by its name without the extension of the system, which the folders of the libraries of the app hold. |
| `vulkanInstanceExtension` | An extension of the Vulkan instance, by its name. |
| `vulkanDeviceExtension` | An extension of the Vulkan device, by its name. |
| `vulkanLayer` | A layer of the Vulkan instance, by its name. |
| `vulkanFeatures` | A struct of features of Vulkan in `data`, with its `sType`, a null `pNext` and `VK_TRUE` in every feature it needs, such as a `VkPhysicalDeviceVulkan12Features`. |
| `webGpuFeature` | A feature of WebGPU, by its value of `WGPUFeatureName` in `value`. |

#### The enum `DeviceRequester.Outcome` of gpu

How the device of a graphics API started with a request.

| Value | Description |
| --- | --- |
| `met` | The device started with everything the request asked. |
| `declined` | The device started without the optional request, which it could not meet. |
| `failed` | The device of the API did not start, for the request or another reason, so the platform tries the next graphics API. |

#### The struct `DeviceRequester.Request` of gpu

What the requester asks of the device of a graphics API.

| Field | Type | Description |
| --- | --- | --- |
| `asks` | `bool` | Whether the requester asks anything of the device of the API, which `false` leaves the rest unread. |
| `required` | `bool` | Whether the device starts only with everything the request asks, so a graphics API that cannot meet it gives way to the next one of the order of the app. An optional request that the device cannot meet leaves out every item of it. |
| `oldestMajor` | `u32` | The major number of the oldest version of the graphics API that the requester takes: the feature level of Direct3D, the version of OpenGL or OpenGL ES or the version of Vulkan, or 0 for any. |
| `oldestMinor` | `u32` | The minor number of that version. |
| `adapter` | `u64` | The locally unique identifier of the adapter of DXGI that the devices of Direct3D draw with alone, or 0 for any. |
| `makesVulkanObjects` | `bool` | Whether the requester makes the instance, picks the GPU and makes the device of Vulkan itself through `createVulkanInstance`, `getVulkanPhysicalDevice` and `createVulkanDevice`, which one requester of a device alone does. |

#### The struct `DeviceRequester.Item` of gpu

An item of a request.

| Field | Type | Description |
| --- | --- | --- |
| `kind` | `enum<ItemKind>` | What the item names. |
| `name` | `string` | The name of a library, an extension or a layer. |
| `value` | `u32` | The value of a feature of WebGPU. |
| `data` | `bytes` | The struct of a group of features of Vulkan. |

#### The struct `DeviceRequester.Made` of gpu

An object of Vulkan that the requester made.

| Field | Type | Description |
| --- | --- | --- |
| `vkResult` | `i32` | The `VkResult` of the call of Vulkan that made it. |
| `handle` | `u64` | The handle of the object, or 0 when the call failed. |

#### The struct `DeviceRequester.VulkanInstanceOptions` of gpu

What the requester makes the Vulkan instance with.

| Field | Type | Description |
| --- | --- | --- |
| `info` | `u64` | The address of the `VkInstanceCreateInfo` that the device made, with the extensions and the layers of every request. |
| `getInstanceProcAddress` | `u64` | The address of `vkGetInstanceProcAddr` of the Vulkan loader. |

#### The struct `DeviceRequester.VulkanDeviceOptions` of gpu

What the requester makes the Vulkan device with.

| Field | Type | Description |
| --- | --- | --- |
| `physicalDevice` | `u64` | The `VkPhysicalDevice` of the device. |
| `info` | `u64` | The address of the `VkDeviceCreateInfo` that the device made, with the extensions and the features of every request. |
| `getInstanceProcAddress` | `u64` | The address of `vkGetInstanceProcAddr` of the Vulkan loader. |

### `haylen.gpu.Device`

A singleton service. The GPU device that draws every frame of the app, as the plugin `haylen.graphics` started it. A device that the engine replaces after a loss keeps its graphics API, so what this service answers stays the same while the app runs. The C++ layer calls it through `gpu::DeviceClient` and implements it through `gpu::DeviceProvider`.

Without a provider: This app has no GPU device.

In Lua: Scripts read the graphics API, the capabilities and the capture tool of the device through `graphics.api`, `graphics.capabilities` and `graphics.captureGpuAsync` of `haylen.graphics` and `haylen.debug`, which read the device itself.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `getApi()` | `enum<Api>` | `frame` | None | Returns the graphics API that the device draws through. |
| `getLanguage()` | `enum<Language>` | `frame` | None | Returns the shader language that the device runs, whose code of a shader package it reads. |
| `getCapabilities()` | `struct<Capabilities>` | `frame` | None | Returns what the device can do. |
| `getCaptureTool()` | `enum<CaptureTool>` | `frame` | `unsupported` | Returns the tool that captures the frames of the device, or `none` with the sentence that says what is missing in the message of the error `unsupported`. |

#### The struct `Device.Capabilities` of gpu

What the device can do, from its GPU when it starts, so the values differ between machines. The sizes are in pixels and the bytes are bytes.

| Field | Type | Description |
| --- | --- | --- |
| `maxImageSize` | `i32` | The largest side of a flat image and of the layers of an array. |
| `maxArrayLayers` | `i32` | The most layers of an array and of a cube array. |
| `maxVolumeSize` | `i32` | The largest side and the most slices of a volume. |
| `maxCubeSize` | `i32` | The largest side of the faces of a cube and of a cube array. |
| `cubeArrays` | `bool` | Whether images of cube arrays exist and programs sample them. |
| `imageViews` | `bool` | Whether the device makes views of ranges of the mip levels and layers of images. |
| `multisampledTextures` | `bool` | Whether programs read the samples of multisampled images one by one. |
| `depthLayers` | `bool` | Whether a pass draws depth into a layer after the first of a depth image of an array, a cube or a cube array. |
| `colorlessFragmentDepth` | `bool` | Whether a draw that writes no color keeps the depth that its fragment stage writes. |
| `depthReadsBesideComparisons` | `bool` | Whether a draw that samples a depth image without a comparison keeps the comparisons of its other samplers. |
| `zeroToOneDepth` | `bool` | Whether the range of depth in clip space is `0` to `1`, rather than `-1` to `1`. |
| `independentBlend` | `bool` | Whether each color target of a pipeline takes a blend and a write mask of its own. |
| `memorylessAttachments` | `bool` | Whether transient images take no memory, as on tile GPUs. |
| `gpuTiming` | `bool` | Whether the device measures the time that the GPU takes for each frame. |
| `passTiming` | `bool` | Whether the device measures the time that the GPU takes for each pass of a frame. |
| `occlusionQueries` | `bool` | Whether passes run occlusion queries, which tell whether any sample of their draws passed the depth and stencil tests. |
| `maxAnisotropy` | `i32` | The most samples of anisotropic filtering that a sampler takes, 1 without it. |
| `maxLodBias` | `f32` | The largest bias of the level of detail that a sampler adds, 0 without a bias. |
| `borderColors` | `bool` | Whether samplers read a border color outside the image. |
| `maxVertexStorageBuffers` | `i32` | The most storage buffers that the vertex stage of a program reads, 0 without storage buffers. |
| `maxFragmentStorageBuffers` | `i32` | The most storage buffers that the fragment stage of a program reads, 0 without storage buffers. |
| `maxStorageBufferSize` | `u64` | The largest storage buffer that a stage reads, in bytes. |
| `indirectBuffers` | `bool` | Whether buffers serve as the arguments of indirect draws and dispatches. |
| `multiDrawIndirect` | `bool` | Whether one indirect draw runs its records of arguments as one command of the graphics API, while other devices run a command for each record. |
| `indirectDrawCount` | `bool` | Whether a count that the GPU wrote into a buffer tells how many records an indirect draw runs. |
| `indirectFirstInstance` | `bool` | Whether the records of indirect draws start their instances at another one than 0. |
| `nativeBundles` | `bool` | Whether a bundle runs as commands that the graphics API recorded once, while other devices run its recorded calls again in each pass. |
| `compute` | `bool` | Whether the device runs compute programs. |
| `maxComputeStorageBuffers` | `i32` | The most storage buffers that a compute program reads and writes, 0 without compute programs. |
| `maxStorageImages` | `i32` | The most storage images that a compute program writes, 0 without compute programs. |
| `readableStorageImages` | `bool` | Whether a compute program reads the storage images of the format `r32Float` that it writes. |
| `maxWorkgroupSizeX` | `i32` | The most invocations of a workgroup along the first axis. |
| `maxWorkgroupSizeY` | `i32` | The most invocations of a workgroup along the second axis. |
| `maxWorkgroupSizeZ` | `i32` | The most invocations of a workgroup along the third axis. |
| `maxWorkgroupInvocations` | `i32` | The most invocations of a workgroup in all. |
| `maxWorkgroupCount` | `i32` | The most workgroups that a dispatch runs along each axis. |
| `subgroups` | `bool` | Whether programs whose fragment stages require subgroups run. |
| `multiview` | `bool` | Whether programs whose vertex stages require multiview run. |
| `externalImages` | `bool` | Whether the device draws into images that an owner outside it made. |
| `frameImports` | `u32` | The kinds of buffers of the platform whose frames the device samples without a copy, as bits whose values are 1 shifted left by the value of each `FrameKind`, 0 on a device that imports none. |
| `frameFormats` | `u32` | The formats of the frames that the device imports, as bits whose values are 1 shifted left by the value of each `FrameFormat`. |
| `maxUniformBlockSize` | `u64` | The most bytes of one uniform block of a program. |

### `haylen.gpu.NativeInterop`

A singleton service. The objects of the graphics API behind the GPU device and its images and buffers, and the native scopes that hand a plugin the commands of the frame, so a plugin records commands of the graphics API itself, such as an SDK that scales the image of a frame, a runtime of XR or the draws of a middleware of interfaces. An image or a buffer is named by the id that the services of the engine hand plugins with it. A scope between passes moves each image and buffer that it uses into the state of the graphics API that it asks for and takes back the states that the plugin leaves them in, while a scope inside a pass, such as the pass that the composer hands a frame source in `composite`, uses none and keeps the attachments of the pass. The states are a `VkImageLayout` on Vulkan and a `D3D12_RESOURCE_STATES` on Direct3D 12, and every other graphics API ignores them. The C++ layer calls it through `gpu::NativeInteropClient` and implements it through `gpu::NativeInteropProvider`.

Without a provider: This app has no GPU device.

In Lua: The objects and the commands of a graphics API are reached only by native code, which no script runs.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `getHandles()` | `struct<NativeHandles>` | `frame` | None | Returns the objects of the graphics API that the device draws with, which stay the same while the device lives. |
| `getImage(image: u64)` | `struct<Image>` | `frame` | `stale`, `unsupported` | Returns the native object of an image, its format and the state it rests in. |
| `getBuffer(buffer: u64)` | `struct<Buffer>` | `frame` | `stale`, `unsupported` | Returns the native object of a buffer, where the buffer starts in it and the state it holds, which changes as the frame records. |
| `beginScope(uses: list<struct<Use>>)` | `struct<Scope>` | `frame` | `invalid`, `stale`, `unsupported` | Begins a native scope between the passes of the frame or inside the pass that is open. Between passes the device first ends what it records and makes every write of the frame visible to the scope, and moves each use into the state it asks for. Until `endScope`, every call of the engine that records, such as a pass, a draw or a copy, breaks the rules of the device. It fails with `invalid` for a scope inside a scope, a bundle or a compute pass, for uses inside a pass and for an image or a buffer that `uses` names twice or that names neither or both, and with `stale` for an image or a buffer that is gone. |
| `endScope(left: list<struct<Use>>)` | Nothing | `frame` | `invalid`, `stale`, `unsupported` | Ends the native scope, makes every write of the scope visible to what follows and returns each use to the state it rests in. A pass then goes on as it began, with the viewport and the scissor over its attachments, the default stencil reference and blend color and no pipeline or bindings. It fails with `invalid` without a scope, for an end that leaves out a use of the scope or names one that the scope did not use, and with validation on Direct3D 12 for a state that the debug layer finds a resource not in. |

#### The struct `NativeInterop.Image` of gpu

The native object of an image and the state it rests in between the calls of the device.

| Field | Type | Description |
| --- | --- | --- |
| `handle` | `u64` | A `VkImage` on Vulkan, an `ID3D12Resource` on Direct3D 12, an `ID3D11Resource` on Direct3D 11, an `id<MTLTexture>` on Metal, the name of a texture, or of a renderbuffer of a multisampled image, on OpenGL, OpenGL ES and WebGL2, and a `WGPUTexture` on WebGPU, where a frame of video that a browser hands as an external texture has none and is 0. A view stands for the object of the image it views. |
| `format` | `u32` | The `VkFormat`, `DXGI_FORMAT`, `MTLPixelFormat`, internal format of OpenGL or `WGPUTextureFormat` of the image. |
| `state` | `u32` | The `VkImageLayout` or the `D3D12_RESOURCE_STATES` that the image rests in, or 0 on the graphics APIs without states. |

#### The struct `NativeInterop.Buffer` of gpu

The native object of a buffer, where the buffer starts in it and the state it holds.

| Field | Type | Description |
| --- | --- | --- |
| `handle` | `u64` | A `VkBuffer` on Vulkan, an `ID3D12Resource` on Direct3D 12, an `ID3D11Buffer` on Direct3D 11, an `id<MTLBuffer>` on Metal, the name of a buffer on OpenGL, OpenGL ES and WebGL2 and a `WGPUBuffer` on WebGPU. |
| `offset` | `u64` | The bytes before the buffer in the native object, which it shares with other buffers or with the copies of earlier frames. |
| `state` | `u32` | The `D3D12_RESOURCE_STATES` of the buffer on Direct3D 12, where a buffer that the device never writes between passes promotes from the common state on its own and holds 0, and 0 on every other graphics API. |

#### The struct `NativeInterop.Use` of gpu

An image or a buffer that a native scope uses, with the state that the scope asks for it as it begins or leaves it in as it ends.

| Field | Type | Description |
| --- | --- | --- |
| `image` | `u64` | The id of the image, or 0 for a buffer. |
| `buffer` | `u64` | The id of the buffer, or 0 for an image. |
| `state` | `u32` | The `VkImageLayout` or the `D3D12_RESOURCE_STATES`, where the state the object rests in moves nothing, and 0 on every other graphics API. |

#### The struct `NativeInterop.Scope` of gpu

What a native scope hands the plugin. Every field is 0 where the frame records nothing, such as on a lost device or in a pass into a window that shows nothing, where the plugin records nothing either.

| Field | Type | Description |
| --- | --- | --- |
| `commands` | `u64` | What records the commands: a `VkCommandBuffer` on Vulkan, an `ID3D12GraphicsCommandList` on Direct3D 12, the `ID3D11DeviceContext` of the device on Direct3D 11, an `id<MTLCommandBuffer>` on Metal and a `WGPUCommandEncoder` on WebGPU, while OpenGL, OpenGL ES and WebGL2 record through their context, which is current on the frame thread, and hold 0. |
| `encoder` | `u64` | Inside a pass, the `id<MTLRenderCommandEncoder>` of Metal or the `WGPURenderPassEncoder` of WebGPU that records the pass, and 0 elsewhere. |
| `target` | `u64` | Inside a pass, the `VkRenderPass` of Vulkan, 0 where its passes render dynamically, the `D3D12_CPU_DESCRIPTOR_HANDLE` of the render target view of the first color of Direct3D 12 and the framebuffer of OpenGL, OpenGL ES and WebGL2, and 0 elsewhere. |
| `colorFormat` | `u32` | Inside a pass, the native format of its first color, which the default framebuffer of a window names none of on OpenGL, OpenGL ES and WebGL2. |
| `depthFormat` | `u32` | Inside a pass, the native format of its depth, or 0 for a pass without one. |
| `samples` | `u32` | Inside a pass, the samples of each of its pixels. |

### `haylen.gpu.DeviceRequests`

A registry service. The requesters that plugins of the process add, which the platform asks in the order they were added before it creates the GPU device of each graphics API that it tries, the stage of the creation of the device: a requester asks for extensions, features, layers, the adapter, a library that loads first or makes the objects of Vulkan itself, and a required request that a graphics API cannot meet makes the platform try the next API of the order of the app. The C++ layer calls it through `gpu::DeviceRequestsClient` and implements it through `gpu::DeviceRequestsProvider`.

In Lua: A device starts before any script of the app runs, so only plugins of C and C++ ask for what it needs.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `add(requester: object<DeviceRequester>, name: string, owner: owner)` | `handle<DeviceRequester>` | `frame` | `invalid`, `stale` | Adds a requester after the requesters added before it, under an owner whose end removes it. |
| `remove(requester: handle<DeviceRequester>)` | Nothing | `frame` | `stale` | Removes a requester, so the devices that start from then on no longer ask it. |

## The context graphics

The composition of each frame of an app, which the frame composer of the engine runs: the renderers that draw into the frame, such as the 2D renderer, the 3D renderer and the renderers of plugins, each a source whose entries the composer orders with the entries of every other source by their order, sends to the screen or to the captures that the app opens and renders through the passes it opens, the decoders of the image files that the textures and the images of the engine read, and the decoders of the video files that the videos of the engine play.

### `haylen.graphics.FrameSource`

An interface. A renderer of a plugin that draws into the frames that the composer composes, as the 2D and the 3D renderers of the engine do. It adds entries while the app draws, such as the views of a renderer of its own, which the composer orders with the canvases of 2D and the views of 3D by their order, and it renders them when the composer asks, on the frame thread. Every function runs on the frame thread, and a function that fails ends the frame as a draw that fails does. The C++ layer calls it through `graphics::FrameSourceClient` and implements it through `graphics::FrameSourceProvider`.

In Lua: A frame source renders inside the passes of the GPU device, which no script reaches, and scripts draw through the canvases of `haylen.graphics2d` and the views of `haylen.graphics3d`.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `beginFrame(frame: struct<Frame>)` | Nothing | `frame` | `failed`, `unsupported` | Starts a frame, before the app draws it. |
| `closeEntry()` | Nothing | `frame` | `failed` | Ends the entry that the source has open, as a capture begins or ends, so what the app draws next opens an entry in the new destination. |
| `prepare()` | Nothing | `frame` | `failed` | Makes what the passes of the frame need, once the app drew the frame and before its textures upload. |
| `upload()` | Nothing | `frame` | `failed` | Writes the buffers of the frame, once its textures uploaded. |
| `readsScreen()` | `bool` | `frame` | None | Returns whether an entry of the screen reads what lies under it in its destination, so the screen draws into an image of its own first. |
| `renderOffscreen(entry: u64)` | Nothing | `frame` | `failed` | Renders the passes of its own that an entry needs before it reaches its destination, in the order the entries began, outside every pass of the composer. |
| `composite(entry: u64, pass: struct<Pass>)` | Nothing | `frame` | `failed`, `unsupported` | Draws an entry into the pass of its destination, which the composer opened. |
| `endFrame()` | Nothing | `frame` | None | Drops what the frame recorded, after the frame was submitted or failed, so the next frame starts clean. |
| `getStats()` | `struct<Stats>` | `frame` | None | Returns what the source did in the last frame. |

#### The enum `FrameSource.PassKind` of graphics

What a pass of the frame draws into.

| Value | Description |
| --- | --- |
| `image` | An image, such as a capture that the app opened, or the image of the screen while an entry reads what lies under it. |
| `swapchain` | The swapchain of the window. |

#### The struct `FrameSource.Frame` of graphics

The frame that begins.

| Field | Type | Description |
| --- | --- | --- |
| `framebuffer` | `vec2` | The size of the framebuffer of the window in pixels. |
| `area` | `rect` | The pixels of the framebuffer that show the design area of the app. |
| `clearColor` | `color` | The color that clears the frame. |

#### The struct `FrameSource.Pass` of graphics

The pass that the composer opened on a destination of the frame, which an entry draws into.

| Field | Type | Description |
| --- | --- | --- |
| `kind` | `enum<PassKind>` | What the pass draws into. |
| `destination` | `u64` | The destination of the pass, 0 for the screen or the capture it goes to, counted from 1, as `addEntry` returned it. |
| `transparent` | `bool` | Whether the pass keeps the alpha that the entries write, which a transparent window and a capture do, while every other pass keeps alpha 1. |
| `samples` | `u32` | The samples of each pixel of the pass. |
| `bounds` | `rect` | The pixels of the destination, the whole image or the framebuffer of the window. |

#### The struct `FrameSource.Stats` of graphics

What a source did on the GPU device in the last frame, which the statistics of the app add to the counters of the composer and of the other sources.

| Field | Type | Description |
| --- | --- | --- |
| `passes` | `u64` | The passes that the source opened itself. |
| `drawCalls` | `u64` | The draw calls that the source made. |

### `haylen.graphics.ImageDecoder`

An interface. Decodes the files of one image format, such as a format that a plugin adds or reads in its own way, which `ImageDecoders` holds. Any thread calls a decoder, so it keeps no state of a file. The C++ layer calls it through `graphics::ImageDecoderClient` and implements it through `graphics::ImageDecoderProvider`.

In Lua: Decoders read files on the threads of the workers, where Lua never runs, and scripts decode the images of every format through `graphics.decodeImage` and load them as `texture` and `image` assets through `haylen.assets`.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `listExtensions(extensions: sink<Extension>)` | Nothing | `any` | None | Writes the extensions of the files of the format into the sink. |
| `recognizes(file: bytes)` | `bool` | `any` | `failed` | Tells from the first bytes of a file whether it belongs to the format. |
| `measure(file: bytes)` | `struct<Size>` | `any` | `failed` | Reads the size that the header of a file that the decoder recognized declares, without decoding a pixel, failing with `failed` for a header that does not read. |
| `decode(file: bytes, target: view)` | Nothing | `any` | `failed` | Decodes a file whose size `measure` read into the view, from the top row and the left pixel, failing with `failed` for data that does not decode. The engine calls it only once it checked the size against the largest side that the caller of the decode allows. |

#### The enum `ImageDecoder.Pixels` of graphics

What the pixels of a decoded image hold.

| Value | Description |
| --- | --- |
| `rgba8` | Colors of sRGB with straight alpha, four bytes for each pixel. |
| `rgbaFloat` | The linear light of an image of high dynamic range, four 32-bit floats for each pixel, which only a texture keeps. |

#### The struct `ImageDecoder.Extension` of graphics

One extension of the files of the format.

| Field | Type | Description |
| --- | --- | --- |
| `text` | `string` | The extension in lowercase with its dot, such as `.jxl`. |

#### The struct `ImageDecoder.Size` of graphics

The size of the image that the header of a file declares.

| Field | Type | Description |
| --- | --- | --- |
| `width` | `i32` | The width in pixels. |
| `height` | `i32` | The height in pixels. |
| `pixels` | `enum<Pixels>` | What the pixels of the image hold. |

### `haylen.graphics.OutputTap`

An interface. A plugin that hears the image of every output of the app in every frame, such as an encoder of video that streams what a car display or a second screen shows. Every function runs on the frame thread, and a function that fails ends the frame as a draw that fails does. The C++ layer calls it through `graphics::OutputTapClient` and implements it through `graphics::OutputTapProvider`.

In Lua: A tap reads the images of the outputs on the GPU through `haylen.gpu.NativeInterop`, which no script reaches.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `tap(image: struct<Image>)` | Nothing | `frame` | `failed`, `unsupported` | Hears the image of an output once the frame drew it and before it reaches its surface, between the passes of the frame, so the tap records its own commands, such as a copy of the image, through a native scope of `haylen.gpu.NativeInterop`. |

#### The struct `OutputTap.Image` of graphics

The image of an output that the frame drew.

| Field | Type | Description |
| --- | --- | --- |
| `surface` | `i32` | The surface of the display that shows the output. |
| `image` | `u64` | The id of the image in `haylen.gpu.NativeInterop`, which holds what the frame drew into the output. |
| `size` | `vec2` | The size of the image in pixels. |

### `haylen.graphics.VideoDecoder`

An interface. Decodes the video files of one format, such as a format that a plugin adds or decodes in its own way, which `VideoDecoders` holds. Any thread calls a decoder, so it keeps no state of a file, and each file that it opens gets a reader of its own. The C++ layer calls it through `graphics::VideoDecoderClient` and implements it through `graphics::VideoDecoderProvider`.

In Lua: Decoders of video files open files and decode frames on the threads of the workers, where Lua never runs, and scripts play the videos of every format through `haylen.video`.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `listExtensions(extensions: sink<Extension>)` | Nothing | `any` | None | Writes the extensions of the files of the format into the sink. |
| `recognizes(file: object<io.PackageReader>)` | `bool` | `any` | `failed` | Tells from the first bytes of a file whether it belongs to the format, reading only what that needs. |
| `open(file: object<io.PackageReader>, path: string)` | `object<platform.VideoReader>` | `any` | `failed` | Opens a file that the decoder recognized and reads its header, on a worker of the I/O pool, failing with `failed` when its data does not decode. |

#### The struct `VideoDecoder.Extension` of graphics

One extension of the files of the format.

| Field | Type | Description |
| --- | --- | --- |
| `text` | `string` | The extension in lowercase with its dot, such as `.mkv`. |

### `haylen.graphics.FrameSources`

A registry service. The sources that draw into the frames of an app besides the 2D and the 3D renderers of the engine, which take part in the frames that begin while they are added, in the order they were added. A source that leaves while a frame renders draws none of its entries from then on. The C++ layer calls it through `graphics::FrameSourcesClient` and implements it through `graphics::FrameSourcesProvider`.

In Lua: A frame source renders inside the passes of the GPU device, which no script reaches, and scripts draw through the canvases of `haylen.graphics2d` and the views of `haylen.graphics3d`.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `add(source: object<FrameSource>, owner: owner)` | `handle<FrameSource>` | `frame` | `invalid`, `stale` | Adds a source until its owner ends or it is removed. |
| `remove(source: handle<FrameSource>)` | Nothing | `frame` | `stale` | Removes a source, whose entries of the frame that renders draw no more. |
| `addEntry(source: handle<FrameSource>, entry: u64, order: i32)` | `u64` | `frame` | `invalid`, `stale` | Adds an entry of the source to the frame, after the entries before it, which the composer draws among the entries of its destination by its order, as the layers of the canvases of 2D and the orders of the views of 3D do, and in the order the entries began for one order. It fails with `invalid` once the frame renders. |
| `addOffscreenEntry(source: handle<FrameSource>, entry: u64)` | Nothing | `frame` | `invalid`, `stale` | Adds an entry of the source that renders only passes of its own, such as a view that draws into a render target, and reaches no destination. It fails with `invalid` once the frame renders. |

### `haylen.graphics.ImageDecoders`

A registry service. The decoders of image files, which every image that the engine reads goes through, starting with the decoders of the engine, of PNG, JPEG, WebP, TGA, BMP and GIF files and of Radiance `.hdr` files. A file whose first bytes a decoder of a plugin recognizes decodes through it before the decoders of the engine, the decoder added last first, and every decode refuses a side longer than the largest side of its caller before a pixel is decoded. The C++ layer calls it through `graphics::ImageDecodersClient` and implements it through `graphics::ImageDecodersProvider`.

In Lua: Decoders read files on the threads of the workers, where Lua never runs, and scripts decode the images of every format through `graphics.decodeImage` and load them as `texture` and `image` assets through `haylen.assets`.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `add(decoder: object<ImageDecoder>, owner: owner)` | `handle<ImageDecoder>` | `frame` | `invalid`, `stale` | Adds a decoder until its owner ends or it is removed. |
| `remove(decoder: handle<ImageDecoder>)` | Nothing | `frame` | `stale` | Removes a decoder. |
| `measure(file: bytes)` | `struct<ImageDecoder.Size>` | `any` | `failed`, `unsupported` | Reads the size that the header of a file declares through the decoder that recognizes it, failing with `unsupported` when none does. |
| `decode(file: bytes, target: view)` | Nothing | `any` | `failed`, `invalid`, `unsupported` | Decodes a file through the decoder that recognizes it into the view, from the top row and the left pixel, failing with `unsupported` when no decoder recognizes it and with `invalid` for a view of another size than the pixels of the size that `measure` reads. |

### `haylen.graphics.OutputTaps`

A registry service. The taps of plugins, which hear the image of every output of the app in every frame, until they are removed or their owners end. The C++ layer calls it through `graphics::OutputTapsClient` and implements it through `graphics::OutputTapsProvider`.

In Lua: A tap reads the images of the outputs on the GPU through `haylen.gpu.NativeInterop`, which no script reaches.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `add(tap: object<OutputTap>, owner: owner)` | `handle<OutputTap>` | `frame` | `invalid`, `stale` | Adds a tap until its owner ends or it is removed. |
| `remove(tap: handle<OutputTap>)` | Nothing | `frame` | `stale` | Removes a tap. |

### `haylen.graphics.Presenter`

A singleton service. What brings each frame of an app onto the swapchains of its surfaces, which every engine provides and which the frame composer calls for every frame that draws: it hears the markers of the frame, waits before the platform reads the input of the next frame, takes the image of the screen where it asks for it and submits and presents the frame. A plugin wraps it to stand between the frames of the app and the display, such as the frame generation of a GPU vendor, which presents frames of its own between the frames of the app, or its latency reduction, which hears the markers and waits before the input of the next frame for as long as keeps the GPU from queuing frames. The C++ layer calls it through `graphics::PresenterClient` and implements it through `graphics::PresenterProvider`.

In Lua: A presenter works on the swapchains and the images of the GPU device, which no script reaches.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `getNeeds()` | `struct<Needs>` | `frame` | None | Returns what the presenter needs of the frames, which the composer reads as every frame begins. |
| `mark(marker: enum<FrameMarker>, frame: u64)` | Nothing | `frame` | None | Hears a moment of a frame. The presenter of the engine keeps nothing of them, and a presenter that wraps it hands them to its middleware. |
| `beforeInputSample(frame: u64)` | Nothing | `frame` | `failed` | Waits, once a frame ended and before the platform reads the input of the next frame, until the displays can take another frame, so the input of the next frame reaches the screen as soon as the displays allow. The presenter of the engine waits for the swapchains of the GPU device, and a latency reduction that wraps it waits for as long as its middleware asks instead. |
| `present(frame: struct<Frame>)` | Nothing | `frame` | `failed`, `unsupported` | Submits the passes of the frame and presents the swapchain of every surface that the frame drew into, after the image of the screen reached the swapchain of the window where the needs ask for that image. The presenter of the engine draws that image into the swapchain itself. |
| `presentImage(image: u64, surface: i32)` | Nothing | `frame` | `failed`, `invalid`, `stale` | Presents an image as a frame of its own, between the passes of the frame of the app that `present` presents, such as a frame that a plugin generated between two frames of the app: it draws the image into the swapchain of the surface and submits and presents it before the frame of the app goes on. |

#### The enum `Presenter.FrameMarker` of graphics

A moment of a frame, in the order that every frame reaches them.

| Value | Description |
| --- | --- |
| `simulationStart` | The engine starts the frame, once the platform handed it the input of the frame. |
| `simulationEnd` | The app finished updating the frame. |
| `renderSubmitStart` | The composer starts recording the passes of the frame. |
| `renderSubmitEnd` | The composer recorded every pass of the frame, before it presents. |
| `presentStart` | The frame starts presenting. |
| `presentEnd` | The frame presented. |
| `inputSample` | The engine reads the input that the platform handed the frame. |

#### The struct `Presenter.Needs` of graphics

What the presenter needs of the frames that the composer composes.

| Field | Type | Description |
| --- | --- | --- |
| `screenImage` | `bool` | Whether the composer draws the screen into an image that `present` hands over and leaves the swapchain of the window to the presenter, instead of drawing the screen straight into the swapchain. |
| `spareImages` | `u32` | How many images of the size and the format of the image of the screen the composer keeps for the presenter, such as the frames that it generates, which `present` hands over with the image of the screen. |

#### The struct `Presenter.Frame` of graphics

The frame that the composer presents.

| Field | Type | Description |
| --- | --- | --- |
| `number` | `u64` | The number of the frame, which grows by one with every frame of the engine and which the markers of the frame name. |
| `screen` | `u64` | The id in `haylen.gpu.NativeInterop` of the image that holds the screen of the frame, while the needs of the presenter ask for it, and 0 when the screen drew straight into the swapchain of the window. |
| `spares` | `list<u64>` | The ids in `haylen.gpu.NativeInterop` of the spare images that the needs of the presenter ask for. |
| `size` | `vec2` | The size of the framebuffer of the window in pixels. |
| `shown` | `bool` | Whether the window shows, so the frame draws into its swapchain. |

### `haylen.graphics.VideoDecoders`

A registry service. The decoders of video files, which every video of the engine opens its file through. A file whose first bytes a decoder of a plugin recognizes opens through it, the decoder added last first, and every other file opens through the decoders of the platform of `haylen.platform.SystemVideoDecoders`. The C++ layer calls it through `graphics::VideoDecodersClient` and implements it through `graphics::VideoDecodersProvider`.

In Lua: Decoders of video files open files and decode frames on the threads of the workers, where Lua never runs, and scripts play the videos of every format through `haylen.video`.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `add(decoder: object<VideoDecoder>, owner: owner)` | `handle<VideoDecoder>` | `frame` | `invalid`, `stale` | Adds a decoder until its owner ends or it is removed. |
| `remove(decoder: handle<VideoDecoder>)` | Nothing | `frame` | `stale` | Removes a decoder. |
| `open(file: object<io.PackageReader>, path: string)` | `object<platform.VideoReader>` | `any` | `failed`, `unsupported` | Opens a reader of a video file through the decoder that recognizes it, or through the decoders of the platform, on a worker of the I/O pool. A file that no decoder opens fails with `unsupported`, while a decoder that fails keeps its own result. |

## The context graphics2d

The 2D renderer of the engine, which the built-in plugin `haylen.graphics2d` provides: the canvases of each frame and the draw lists that plugins of every language record once and send to a canvas in one call, as the UI sends what its nodes paint.

### `haylen.graphics2d.Canvases2D`

A singleton service. The canvases of the 2D renderer that a frame draws, which plugins of every language begin while the app draws a frame, such as in a hook of the stage `haylen.stage.render`. A canvas lasts until the next one begins or the frame ends, and canvases reach the screen by their order, lowest first. The C++ layer calls it through `graphics2d::Canvases2DClient` and implements it through `graphics2d::Canvases2DProvider`.

In Lua: Scripts draw through the canvases and the draw functions of `haylen.graphics2d`, which reach the 2D renderer itself and keep their lists in it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `beginScreen(canvas: struct<Canvas>)` | Nothing | `frame` | `invalid`, `unsupported` | Begins a canvas in the units of the screen, with the origin at the top left of the visible screen. |
| `beginWorld(camera: struct<Camera>, canvas: struct<Canvas>)` | Nothing | `frame` | `invalid`, `unsupported` | Begins a canvas of a world, seen through a camera. |
| `draw(list: handle<DrawList2D>)` | Nothing | `frame` | `stale`, `invalid` | Draws a list into the canvas that is open, in one call, in the order it recorded its draws. |

#### The enum `Canvases2D.Sort` of graphics2d

How the draws of a canvas sort.

| Value | Description |
| --- | --- |
| `layer` | By their layer, and draws of one layer in the order they came. |
| `depth` | By their layer and then their depth. |
| `y` | By their layer and then the bottom of what they draw, so what stands lower draws in front. |

#### The struct `Canvases2D.Canvas` of graphics2d

How a canvas draws.

| Field | Type | Description |
| --- | --- | --- |
| `order` | `i32` | Where the canvas reaches the screen among the canvases of the frame, lowest first, and canvases of one order in the order they began. |
| `sort` | `enum<Sort>` | How its draws sort. |

#### The struct `Canvases2D.Camera` of graphics2d

The view of a canvas of a world.

| Field | Type | Description |
| --- | --- | --- |
| `position` | `vec2` | The point of the world at the center of the view. |
| `zoom` | `f32` | The zoom of the view, above 0. |
| `rotation` | `f32` | The turn of the view, in radians. |

### `haylen.graphics2d.PolygonShapes2D`

A singleton service. The rounded polygons of plugins and the morphs between them, each kept with its triangles until it is released or its owner ends. The shapes and boxes of `DrawLists2D` take one as their form by its handle, and a morph shows its progress as its list draws, so a plugin that moves it records nothing again. The C++ layer calls it through `graphics2d::PolygonShapes2DClient` and implements it through `graphics2d::PolygonShapes2DProvider`.

In Lua: Scripts make the same shapes with `newPolygon` and `newMorph` of `haylen.graphics2d`, which tweens animate.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `create(owner: owner, options: struct<Polygon>)` | `handle<PolygonShape2D>` | `frame` | `invalid`, `unsupported` | Makes a polygon, kept until it is released or the owner ends. |
| `createMorph(owner: owner, start: handle<PolygonShape2D>, finish: handle<PolygonShape2D>, options: struct<Morph>)` | `handle<PolygonShape2D>` | `frame` | `stale`, `invalid`, `unsupported` | Makes the morph from what one shape shows to what another one shows. |
| `release(shape: handle<PolygonShape2D>)` | Nothing | `frame` | `stale` | Lets go of a shape, which the draws that hold it keep until their list clears. |
| `setProgress(shape: handle<PolygonShape2D>, progress: f32)` | Nothing | `frame` | `stale`, `invalid` | Moves a morph, which every draw that holds it follows. A shape that does not morph keeps its form at any progress. |
| `contains(shape: handle<PolygonShape2D>, area: rect, point: vec2)` | `bool` | `frame` | `stale` | Tells whether a point lies inside the shape that fills an area. |

#### The enum `PolygonShapes2D.Kind` of graphics2d

What a polygon is.

| Value | Description |
| --- | --- |
| `regular` | A polygon of equal sides with a corner at the top, centered in the largest square of its area. |
| `star` | A star with a corner at the top, centered in the largest square of its area. |
| `circle` | A circle centered in the largest square of its area. |
| `rectangle` | A rectangle that fills its area. |
| `pill` | A rectangle that fills its area, whose shorter sides are half circles. |
| `custom` | A polygon of the vertices it lists. |

#### The struct `PolygonShapes2D.Vertex` of graphics2d

A corner of a custom polygon.

| Field | Type | Description |
| --- | --- | --- |
| `position` | `vec2` | The share of the width and of the height of the area where the corner lies, from (0, 0) at the top left to (1, 1) at the bottom right. |
| `rounding` | `f32` | The rounding of the corner, or a number below 0 for the rounding of the polygon. |
| `smoothing` | `f32` | The smoothing of the corner, or a number below 0 for the smoothing of the polygon. |

#### The struct `PolygonShapes2D.Polygon` of graphics2d

A polygon whose corners round into arcs, without a size of its own.

| Field | Type | Description |
| --- | --- | --- |
| `kind` | `enum<Kind>` | What the polygon is. |
| `points` | `u32` | The corners of a regular polygon or the outer corners of a star, from 3 to 128. The other kinds leave it out. |
| `innerRadius` | `f32` | The radius of the inner corners of a star as a share of its outer radius, above 0 and at most 1. The other kinds leave it out. |
| `rounding` | `f32` | The radius of the corners as a share of half the shorter side of the area, which shrinks where two corners do not fit the side between them. A circle and a pill leave it out. |
| `innerRounding` | `f32` | The rounding of the inner corners of a star, or a number below 0 for the rounding of the polygon. |
| `smoothing` | `f32` | The share of each arc, from 0 to 1, that turns into a curve that leaves the sides without a kink. |
| `rotation` | `f32` | The clockwise turn of the outline around the middle of the area, in radians. |
| `vertices` | `list<struct<Vertex>>` | The corners of a custom polygon around its outline, from 3 to 128, whose sides never cross. The other kinds leave them out. |

#### The struct `PolygonShapes2D.Morph` of graphics2d

How a morph is made.

| Field | Type | Description |
| --- | --- | --- |
| `progress` | `f32` | How far the morph has come when it is made, from 0, its start, to 1, its finish. A progress past either end carries the way on. |

### `haylen.graphics2d.DrawLists2D`

A singleton service. The draw lists of plugins, each a command buffer of 2D draws in units of the canvas that draws it, kept until it is released or its owner ends. A list records once and draws every frame through `Canvases2D.draw` until what it draws changes, and clearing it keeps its storage, so a list that records the same draws again allocates nothing. The C++ layer calls it through `graphics2d::DrawLists2DClient` and implements it through `graphics2d::DrawLists2DProvider`.

In Lua: Scripts draw through the canvases and the draw functions of `haylen.graphics2d`, which reach the 2D renderer itself and keep their lists in it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `create(owner: owner, options: struct<Options>)` | `handle<DrawList2D>` | `frame` | `unsupported` | Makes an empty list, kept until it is released or the owner ends. |
| `release(list: handle<DrawList2D>)` | Nothing | `frame` | `stale` | Lets go of a list. |
| `clear(list: handle<DrawList2D>)` | Nothing | `frame` | `stale` | Forgets the draws of a list and keeps its storage, so the draws that it records next reuse it. |
| `addShape(list: handle<DrawList2D>, shape: struct<Shape>)` | Nothing | `frame` | `stale`, `unsupported` | Records a shape. |
| `addGlass(list: handle<DrawList2D>, shape: struct<Shape>, glass: struct<Glass>)` | Nothing | `frame` | `stale`, `invalid`, `unsupported` | Records a glass shape, which blurs and grades what lies behind it. |
| `addBox(list: handle<DrawList2D>, rect: rect, box: struct<Box>)` | Nothing | `frame` | `stale`, `invalid`, `unsupported` | Records a box. |
| `addPolygon(list: handle<DrawList2D>, points: list<vec2>, color: color)` | Nothing | `frame` | `stale`, `invalid` | Records a filled polygon, whose outline fades over a fringe one pixel wide. |
| `addPolyline(list: handle<DrawList2D>, points: list<vec2>, line: struct<Line>)` | Nothing | `frame` | `stale`, `invalid`, `unsupported` | Records a line through points, whose segments meet in the joins of one stroke. |
| `addText(list: handle<DrawList2D>, content: string, text: struct<Text>)` | Nothing | `frame` | `stale`, `invalid`, `unsupported` | Records a block of text, which the list lays out once as it records it. |
| `addStream(list: handle<DrawList2D>, stream: struct<Stream>)` | Nothing | `frame` | `stale`, `invalid`, `unsupported` | Records the newest frame of a video stream of a plugin, which the list draws as the stream changes, without recording it again. The stream uploads its newest frame at the start of every frame of the app from then on. Fails with `invalid` for a stream that no native part opened. |
| `pushClip(list: handle<DrawList2D>, rect: rect, radius: f32)` | Nothing | `frame` | `stale` | Clips what the list draws after the call to a rectangle whose corners round by a radius, inside the clip before it, until `popClip`. |
| `popClip(list: handle<DrawList2D>)` | Nothing | `frame` | `stale`, `invalid` | Ends the clip that the last `pushClip` began. |
| `pushFade(list: handle<DrawList2D>, fade: struct<Fade>)` | Nothing | `frame` | `stale`, `unsupported` | Fades what the list draws after the call toward the edges of a rectangle, until `popFade`. |
| `popFade(list: handle<DrawList2D>)` | Nothing | `frame` | `stale`, `invalid` | Ends the fade that the last `pushFade` began. |
| `pushFilter(list: handle<DrawList2D>, colors: list<f32>)` | Nothing | `frame` | `stale`, `invalid` | Grades the colors of what the list draws after the call through a color matrix, as one group, until `popFilter`. |
| `popFilter(list: handle<DrawList2D>)` | Nothing | `frame` | `stale`, `invalid` | Ends the filter that the last `pushFilter` began. |

#### The enum `DrawLists2D.ShapeKind` of graphics2d

The outline of a shape.

| Value | Description |
| --- | --- |
| `rectangle` | A rectangle that rounds its corners by their radii. |
| `ellipse` | An ellipse that fills the bounds. |

#### The enum `DrawLists2D.Blend` of graphics2d

How a draw mixes with what lies below it.

| Value | Description |
| --- | --- |
| `alpha` | Mixes by the alpha of what draws. |
| `additive` | Adds the colors, which lights what lies below. |
| `multiply` | Multiplies the colors, which darkens what lies below. |
| `screen` | Lightens by the inverse of a multiply. |
| `premultiplied` | Mixes colors whose alpha already multiplies them. |
| `erase` | Erases what lies below by the alpha of what draws. |
| `opaque` | Replaces what lies below. |
| `overlay` | Multiplies the dark colors and screens the light ones of what lies below. |
| `darken` | Keeps the darker of the two colors. |
| `lighten` | Keeps the lighter of the two colors. |
| `colorDodge` | Brightens what lies below by the color. |
| `colorBurn` | Darkens what lies below by the color. |
| `hardLight` | Multiplies or screens by the color of what draws. |
| `softLight` | Darkens or lightens softly by the color of what draws. |
| `difference` | Takes the difference of the two colors. |
| `exclusion` | Takes the difference of the two colors with less contrast. |

#### The enum `DrawLists2D.Join` of graphics2d

How the segments of a line meet.

| Value | Description |
| --- | --- |
| `miter` | In a sharp corner. |
| `round` | In a round corner. |
| `bevel` | In a cut corner. |

#### The enum `DrawLists2D.Cap` of graphics2d

How a line that is not closed ends.

| Value | Description |
| --- | --- |
| `butt` | Flat at its last point. |
| `round` | Round past its last point. |
| `square` | Flat past its last point by half its width. |

#### The enum `DrawLists2D.CornerShape` of graphics2d

The curve of the corners of a box.

| Value | Description |
| --- | --- |
| `round` | An ellipse. |
| `cut` | A straight line. |
| `superellipse` | The curve of the exponent of the box. |
| `continuous` | A smooth curve that leaves the sides without a kink, as the corners of app icons do. |

#### The enum `DrawLists2D.BorderStyle` of graphics2d

How a border or an outline draws.

| Value | Description |
| --- | --- |
| `solid` | As one line. |
| `dashed` | As dashes. |
| `dotted` | As round dots. |

#### The enum `DrawLists2D.BorderAlign` of graphics2d

Where the border of a box lies against its rectangle.

| Value | Description |
| --- | --- |
| `inside` | Inside the rectangle. |
| `center` | Centered on its edge. |
| `outside` | Outside the rectangle. |

#### The enum `DrawLists2D.BlurKind` of graphics2d

Where the position of a pixel along a progressive blur comes from.

| Value | Description |
| --- | --- |
| `linear` | The line from one point to another. |
| `radial` | The distance from a center, which reaches 1 at the reach. |
| `map` | The red channel of the frames of a video stream, stretched over the shape. |

#### The enum `DrawLists2D.BlurEdge` of graphics2d

What a progressive blur does at the edges of the shape.

| Value | Description |
| --- | --- |
| `unbounded` | It mixes with what lies past them. |
| `bounded` | It reads nothing past them. |

#### The struct `DrawLists2D.Options` of graphics2d

How a list is made.

| Field | Type | Description |
| --- | --- | --- |
| `capacity` | `u32` | The draws that the list makes room for when it is made, so recording that many draws allocates no room for them, or 0 for a list that grows as it records. |

#### The struct `DrawLists2D.Shape` of graphics2d

A rectangle with rounded corners or an ellipse, turned around its center, whose edge fades over one pixel of the screen at any size, zoom and rotation, such as a circle, a capsule, a ring or an arc, or a rounded polygon.

| Field | Type | Description |
| --- | --- | --- |
| `kind` | `enum<ShapeKind>` | The outline of the shape. |
| `bounds` | `rect` | The area of the shape before it turns. |
| `radii` | `vec4` | The radius of the top-left, top-right, bottom-right and bottom-left corners of a rectangle, each at most half the shorter side. |
| `rotation` | `f32` | The turn of the shape around its center, in radians. |
| `startAngle` | `f32` | Where the part that draws starts, in radians clockwise from the x axis of the shape. |
| `sweep` | `f32` | How far the part that draws turns clockwise from its start, in radians, where a full turn draws the whole shape. |
| `color` | `color` | The color of the fill. |
| `borderWidth` | `f32` | The width of the border, which runs inside the edge over the fill, at most half the shorter side. |
| `borderColor` | `color` | The color of the border. |
| `softness` | `f32` | Widens the fade of the edge to this many units, centered on the edge, such as for a soft shadow. |
| `blend` | `enum<Blend>` | How the shape mixes with what lies below it. |
| `polygon` | `handle<PolygonShape2D>` | The shape of `PolygonShapes2D` that fills the bounds in place of the rectangle or the ellipse, or 0 for none. It draws whole and leaves out the start angle and the sweep. |

#### The struct `DrawLists2D.BlurStop` of graphics2d

The radius of a progressive blur at a position.

| Field | Type | Description |
| --- | --- | --- |
| `offset` | `f32` | The position from 0 to 1. |
| `radius` | `f32` | The radius there, which eases into the one of the next stop. |

#### The struct `DrawLists2D.BlurMap` of graphics2d

How the radius of a blur changes over a shape. Its points are shares of the bounds of the shape, from (0, 0) at the top left to (1, 1) at the bottom right.

| Field | Type | Description |
| --- | --- | --- |
| `kind` | `enum<BlurKind>` | Where the position of a pixel comes from. |
| `edge` | `enum<BlurEdge>` | What the blur does at the edges of the shape. |
| `from` | `vec2` | Where a linear blur starts, at the position 0. |
| `to` | `vec2` | Where a linear blur ends, at the position 1. |
| `center` | `vec2` | The center of a radial blur, at the position 0. |
| `reach` | `vec2` | How far from its center a radial blur reaches the position 1 along each axis. |
| `stops` | `list<struct<BlurStop>>` | From 1 to 8 stops by their offsets, or none for no progressive blur. |
| `plugin` | `string` | The id of the plugin that opened the video stream of a blur of the kind `map`. |
| `stream` | `string` | The name of that video stream. |

#### The struct `DrawLists2D.Glass` of graphics2d

How a glass shape shows what its canvas and the canvases before it drew behind it in this frame.

| Field | Type | Description |
| --- | --- | --- |
| `blur` | `f32` | The radius that blurs the image behind, where 0 keeps it sharp. |
| `saturation` | `f32` | Scales the colors away from their gray, where 0 makes them gray, 1 keeps them and more makes them richer. |
| `brightness` | `f32` | Multiplies the colors, where 1 keeps them and more makes the glass lighter. |
| `colors` | `list<f32>` | The color matrix that grades the colors after the saturation and the brightness, four rows of five numbers that make red, green, blue and alpha, or an empty list that keeps the colors. |
| `tint` | `color` | The color that mixes over the image behind by its alpha, such as the white haze of frosted glass. |
| `rim` | `f32` | Brightens a band along the edge as if light caught it, from 0 for none to 1. |
| `rimWidth` | `f32` | The width of the band of the rim. |
| `refraction` | `f32` | Bends the image near the edge, which shows what lies up to this far past the edge at the edge itself. |
| `blurMap` | `struct<BlurMap>` | A blur whose radius changes over the shape, which adds to `blur` as two Gaussian blurs do, or one without stops for none. |

#### The struct `DrawLists2D.Shadow` of graphics2d

A shadow of a box, blurred by a Gaussian whose deviation is half the blur.

| Field | Type | Description |
| --- | --- | --- |
| `offset` | `vec2` | How far the shadow moves. |
| `blur` | `f32` | The blur of the shadow. |
| `spread` | `f32` | How far an outer shadow grows or an inner one moves in. |
| `color` | `color` | The color of the shadow. |
| `inset` | `bool` | Whether the shadow falls inside the border instead of outside the box. |

#### The struct `DrawLists2D.Box` of graphics2d

The look of a box of an interface, such as a card, a button or a panel, whose edges fade over one pixel at any size and zoom.

| Field | Type | Description |
| --- | --- | --- |
| `color` | `color` | The color of the background. |
| `radii` | `vec4` | The radius of the top-left, top-right, bottom-right and bottom-left corners. |
| `corner` | `enum<CornerShape>` | The curve of every corner. |
| `exponent` | `f32` | The exponent of superellipse corners, from 1 to 32, where 2 is round and a larger one squarer. |
| `borderWidths` | `vec4` | The width of the top, right, bottom and left sides of the border. |
| `borderColor` | `color` | The color of the border. |
| `borderStyle` | `enum<BorderStyle>` | How the border draws. |
| `borderAlign` | `enum<BorderAlign>` | Where the border lies against the rectangle. |
| `dash` | `f32` | The length of the dashes of a dashed border, or 0 for 3 times the widest side. |
| `gap` | `f32` | The gap between the dashes or the dots of the border, or 0 for its default. |
| `outlineWidth` | `f32` | The width of the line around the box outside its border, or 0 for none. |
| `outlineColor` | `color` | The color of the outline. |
| `outlineOffset` | `f32` | How far outside the border the outline runs. |
| `shadows` | `list<struct<Shadow>>` | The shadows from the one on top, where the outer ones fall below the box and the inner ones over its background. |
| `polygon` | `handle<PolygonShape2D>` | The shape of `PolygonShapes2D` that fills the rectangle in place of the box with its corners, or 0 for none. Its whole border takes the width of the top side. |

#### The struct `DrawLists2D.Line` of graphics2d

How a line through points draws, whose edges fade over one pixel.

| Field | Type | Description |
| --- | --- | --- |
| `width` | `f32` | The width of the line. |
| `color` | `color` | The color of the line. |
| `join` | `enum<Join>` | How its segments meet. |
| `cap` | `enum<Cap>` | How its ends look. |
| `closed` | `bool` | Whether the line joins its last point back to its first. |

#### The struct `DrawLists2D.Text` of graphics2d

How a block of text draws.

| Field | Type | Description |
| --- | --- | --- |
| `family` | `string` | The name of the font family, such as `default`, `monospace` or one that the app or a plugin added. |
| `size` | `f32` | The size of the font. |
| `color` | `color` | The color of the text. |
| `position` | `vec2` | Where the top left of the block lands. |
| `maxWidth` | `f32` | The width that wraps the lines, or 0 for lines that never wrap. |
| `bold` | `bool` | Whether the text takes the bold face of the family. |
| `italic` | `bool` | Whether the text takes the italic face of the family. |

#### The struct `DrawLists2D.Stream` of graphics2d

How a video stream of a plugin draws, such as the frames of a camera, a player of video or a renderer of a plugin that hands its images to `haylen.platform.VideoStream`.

| Field | Type | Description |
| --- | --- | --- |
| `plugin` | `string` | The id of the plugin that opened the stream. |
| `name` | `string` | The name of the stream. |
| `area` | `rect` | The rectangle that the frame stretches over. |
| `source` | `rect` | The pixels of the frame that draw, or an empty rectangle for the whole frame, which follows the size of every new frame. |
| `tint` | `color` | The color that multiplies the frame. |

#### The struct `DrawLists2D.Fade` of graphics2d

How the draws fade out toward the edges of a rectangle, over a length inward from each edge, from the strength of that edge at the edge to nothing at the length.

| Field | Type | Description |
| --- | --- | --- |
| `rect` | `rect` | The rectangle. |
| `length` | `f32` | How far in from each edge the fade reaches. |
| `left` | `f32` | The strength of the left edge, where 0 keeps the draws and 1 leaves nothing of them at the edge. |
| `top` | `f32` | The strength of the top edge. |
| `right` | `f32` | The strength of the right edge. |
| `bottom` | `f32` | The strength of the bottom edge. |

## The context graphics3d

The 3D renderer of the engine, which the built-in plugin `haylen.graphics3d` provides: the materials, the effects of the post chain, the tone mappings and the passes that plugins of every language add to the views.

### `haylen.graphics3d.Antialiasing3D`

An interface. A way of a plugin to smooth the edges of the 3D views whose cameras name it, after a view drew its light and before its exposure, its effects and its output read it, as the built-in methods `temporal`, `fxaa` and `smaa` do, such as an upscaler of a maker of GPUs that gathers the samples of many frames. The method records its work through the native scopes of `haylen.gpu.NativeInterop` between the passes of the view, reading and writing the images that the frame names by their ids. Every function runs on the frame thread, and a function that fails ends the frame as a draw that fails does. The C++ layer calls it through `graphics3d::Antialiasing3DClient` and implements it through `graphics3d::Antialiasing3DProvider`.

In Lua: An antialiasing of a plugin records the commands of the graphics API through `haylen.gpu.NativeInterop`, which no script reaches, and scripts pick a method by its name in the `antialiasing` of a camera.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `getNeeds()` | `struct<Needs>` | `frame` | `failed` | Returns what the method reads of a view, which the renderer asks once when the method is added. |
| `getJitter(frame: u64)` | `vec2` | `frame` | `failed` | Returns the offset of the samples of a view in a frame, in pixels right and down, within half a pixel of the center. |
| `render(frame: struct<Frame>)` | `struct<Result>` | `frame` | `failed`, `unsupported` | Smooths the light of the view between the passes of its frame and returns the images that hold the result. |

#### The struct `Antialiasing3D.Needs` of graphics3d

What the method reads of a view beyond its light.

| Field | Type | Description |
| --- | --- | --- |
| `motion` | `bool` | Whether the view draws the motion of each pixel since the frame before into its G-buffer, which the frame names in `motion` with the depth image. |
| `jitter` | `bool` | Whether the view offsets its samples in every frame by the jitter that `getJitter` returns. |
| `reactive` | `bool` | Whether the view draws its reactive mask, which the frame names in `reactive`. |
| `color` | `bool` | Whether the view keeps its colors in an image of its own, which the frame names in `color`. |

#### The struct `Antialiasing3D.Frame` of graphics3d

The view that the method smooths. Images are the ids of `haylen.gpu.NativeInterop`, 0 where the view has none, and an image of a view of two eyes is an array of two layers, one for each eye.

| Field | Type | Description |
| --- | --- | --- |
| `view` | `u64` | The slot of the view, which keeps its number while the view draws in later frames, so a method keeps its own images for each slot. |
| `frame` | `u64` | The count of the frames that the slot drew before this one, from 0 in its first frame, which the jitter follows. |
| `views` | `u32` | The count of the views of the view, 1, or 2 for a view of two eyes. |
| `size` | `vec2` | The size of each eye in pixels. |
| `compresses` | `bool` | Whether the light is compressed as x / (1 + x), as in a view of 8 bits. |
| `light` | `u64` | The image of the light of the view, one sample of light times the exposure in each pixel, premultiplied by its alpha. |
| `output` | `u64` | An image of the size and the format of the light that the method may write its result into. |
| `additive` | `u64` | The light that the blended surfaces and the effects of a view whose camera clears only its depth add to what lies behind the view, which the method smooths as it smooths the light. |
| `additiveOutput` | `u64` | An image that the method may write the smooth added light into. |
| `depth` | `u64` | The depth image of the G-buffer, where the method asked for the motion. |
| `farDepth` | `f32` | The depth that the depth image holds where no surface drew. |
| `motion` | `u64` | The image that holds in its red and green channels the distance in pixels that each pixel moved since the frame before, current minus previous, without the jitter of either frame, where the method asked for it. |
| `jitter` | `vec2` | The offset of the samples of this frame in pixels, right and down. |
| `previousJitter` | `vec2` | The offset of the samples of the frame before. |
| `viewMatrix` | `mat4` | The view matrix of the camera, of its left eye in a view of two eyes. |
| `projection` | `mat4` | The projection of the camera without the jitter, of its left eye in a view of two eyes, with the depth range of the graphics API and the reversed depth of the renderer. |
| `history` | `bool` | Whether the frames before show the same view, which is false in the first frame of a slot, after the view changed its size and after a cut of its camera. |
| `stillFrames` | `u64` | The count of the frames in a row whose light changed only by the jitter, which a method may gather as one image. |
| `exposure` | `f32` | The exposure that the light of the view already carries, the exposure of the camera. |
| `autoExposure` | `u64` | The image of one texel whose red channel holds in stops the automatic exposure that the output of the view applied over `exposure` in the frame before, so the light times 2 to that power is the light that the view showed, where the camera adapts its exposure and a frame before measured it. |
| `reactive` | `u64` | The reactive mask of the view, where the method asked for it, which holds in its red channel how much the blended surfaces of the materials that write it cover each pixel in front of its opaque surfaces, from 0 to 1. |
| `color` | `u64` | The image of the colors of the view, where the method asked for it, as the view lands them on a clear destination of the size of its area, encoded for the display and before any canvas or GUI draws over the view, such as the image that a frame generation of a GPU vendor reads with the frame that the presenter presents. The view writes it once its output drew, after `render` returned, and keeps it until the slot draws again. |

#### The struct `Antialiasing3D.Result` of graphics3d

What the method made of the frame.

| Field | Type | Description |
| --- | --- | --- |
| `light` | `u64` | The image that holds the smooth light, the output of the frame or an image of the method that stays as it is until the method runs again for the slot. |
| `additive` | `u64` | The image that holds the smooth added light in a view that has it, and 0 in every other view. |
| `settling` | `bool` | Whether the light still changes in a view that holds still, such as while samples gather over frames, so an app that redraws on change keeps drawing. |

### `haylen.graphics3d.BehaviorCall3D`

An interface. One run of a node of a behavior graph, through which its operation reads the inputs, writes the outputs and activates the flows, each by its place among the sockets of its kind that the operation declared. It stays valid for the call alone. The C++ layer calls it through `graphics3d::BehaviorCall3DClient` and implements it through `graphics3d::BehaviorCall3DProvider`.

In Lua: the module `haylen.graphics3d` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `getInput(input: u32)` | `struct<Value>` | `frame` | `invalid` | Returns the value of an input. |
| `setOutput(output: u32, value: struct<Value>)` | Nothing | `frame` | `invalid`, `unsupported` | Writes an output, which the nodes that take it read from then on. |
| `follow(flow: u32)` | Nothing | `frame` | `invalid` | Activates an output flow once the call returns. Several flows run in the order of their calls, each to its end before the next one. |
| `resume(step: u32)` | Nothing | `frame` | `invalid` | Runs the node again with a step once every flow that the call activated ended, such as for the next round of a loop. |
| `delay(flow: u32, seconds: f64)` | `bool` | `frame` | `invalid` | Activates an output flow after a time. |
| `cancelDelays()` | Nothing | `frame` | None | Forgets the flows of the node that wait for their time. |
| `getState(index: u32)` | `i64` | `frame` | `invalid` | Returns a number that the graph keeps for the node between its runs. |
| `setState(index: u32, value: i64)` | Nothing | `frame` | `invalid` | Sets a number that the graph keeps for the node. |
| `getProperty(pointer: string)` | `struct<Value>` | `frame` | `notFound` | Reads a property of the model by its pointer in the object model of the file. |
| `setProperty(pointer: string, value: struct<Value>)` | Nothing | `frame` | `notFound`, `invalid`, `unsupported` | Sets a property of the model and ends the motion that the graph gives it. Fails with `invalid` for a property that only the engine sets and for a value of another type. |
| `getTime()` | `f64` | `frame` | None | Returns the seconds that the graph ran. |

#### The enum `BehaviorCall3D.ValueType` of graphics3d

The type of a value of a behavior graph.

| Value | Description |
| --- | --- |
| `bool` | One number that is 0 for false and 1 for true. |
| `float` | One number. |
| `float2` | A vector of two numbers. |
| `float3` | A vector of three numbers. |
| `float4` | A vector of four numbers, such as a color or a rotation. |
| `float2x2` | A matrix of four numbers, one column after another. |
| `float3x3` | A matrix of nine numbers, one column after another. |
| `float4x4` | A matrix of sixteen numbers, one column after another. |
| `int` | One whole number of 32 bits with a sign. |
| `ref` | A reference to an object of the file, which `reference` names. |
| `custom` | A type that an extension defines, whose values hold nothing that the graph reads. |

#### The struct `BehaviorCall3D.Value` of graphics3d

A value of a behavior graph.

| Field | Type | Description |
| --- | --- | --- |
| `type` | `enum<ValueType>` | The type of the value. |
| `numbers` | `list<f64>` | The numbers of the value, as many as its type holds, and none for a reference. The numbers of a value that a call returns stay valid until the next call. |
| `reference` | `string` | The pointer of the object that a reference names in the object model of the file, such as `/nodes/3`, or empty for a reference to nothing. The text of a value that a call returns stays valid until the next call. |

### `haylen.graphics3d.BehaviorOperation3D`

An interface. An operation of the nodes of behavior graphs that a glTF extension defines, such as one that spawns an enemy. The engine asks it once for each node of a graph that names it, and every copy of the model that runs the graph shares the answer, so what a node remembers lives in the numbers that the graph keeps for it. The C++ layer calls it through `graphics3d::BehaviorOperation3DClient` and implements it through `graphics3d::BehaviorOperation3DProvider`.

In Lua: the module `haylen.graphics3d` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `create(sockets: sink<Socket>, options: struct<Options>)` | `struct<Node>` | `frame` | `invalid`, `failed`, `unsupported` | Declares the sockets of a node, in the order that the operation names them by when it runs. A node whose file declares other sockets for the operation does nothing. Fails with `invalid` for a configuration that breaks the rules of the operation, which stops the graph with the sentence, and with `unsupported` for one that the operation does not know, whose node does nothing. |
| `evaluate(node: u64, call: object<BehaviorCall3D>)` | Nothing | `frame` | `failed` | Writes the outputs of a node without entries and without a trigger from its inputs, whenever the graph reads them after something changed. |
| `activate(node: u64, call: object<BehaviorCall3D>, activation: struct<Activation>)` | Nothing | `frame` | `failed`, `unsupported` | Runs a node that a flow or its trigger activates. |
| `destroy(node: u64)` | Nothing | `frame` | None | Lets go of a node once no graph runs it. |

#### The enum `BehaviorOperation3D.SocketKind` of graphics3d

What a socket of a node carries.

| Value | Description |
| --- | --- |
| `input` | A value that the node takes. |
| `output` | A value that the node gives. |
| `entry` | A flow that activates the node. |
| `flow` | A flow that the node activates. |

#### The enum `BehaviorOperation3D.Trigger` of graphics3d

What activates a node besides the flows that lead to it.

| Value | Description |
| --- | --- |
| `none` | Nothing else activates the node. |
| `start` | The start of the graph activates the node once. |
| `tick` | Every update of the graph activates the node, such as a node that waits for something of the app. |

#### The struct `BehaviorOperation3D.Socket` of graphics3d

A socket of a node.

| Field | Type | Description |
| --- | --- | --- |
| `kind` | `enum<SocketKind>` | What the socket carries. |
| `id` | `string` | The name of the socket in the file. |
| `type` | `enum<BehaviorCall3D.ValueType>` | The type of the value of an input or an output, which counts for no flow. |

#### The struct `BehaviorOperation3D.Options` of graphics3d

A node of a graph that names the operation.

| Field | Type | Description |
| --- | --- | --- |
| `configuration` | `string` | The configuration of the node, a JSON object that holds the list of the values of each of its keys. |
| `inputs` | `list<struct<Socket>>` | The inputs of the node with the types of the values that the graph gives them. |

#### The struct `BehaviorOperation3D.Node` of graphics3d

What the operation keeps for a node.

| Field | Type | Description |
| --- | --- | --- |
| `id` | `u64` | A number that names the node in the other functions. |
| `trigger` | `enum<Trigger>` | What activates the node besides the flows that lead to it. |
| `stateCount` | `u32` | How many numbers each graph that runs keeps for the node between its runs. |

#### The struct `BehaviorOperation3D.Activation` of graphics3d

Why a node runs.

| Field | Type | Description |
| --- | --- | --- |
| `entry` | `u32` | The place of the flow that activated the node among the entries that the operation declared, from 0. It is 0 for a trigger. |
| `step` | `u32` | The step that `resume` named, or 0 for a run that a flow or a trigger began. |

### `haylen.graphics3d.CameraControl3D`

An interface. A kind of camera control of a plugin, which makes one control for each camera that an app moves with it. Every function runs on the frame thread, and a function that fails reaches the caller of the control as an error. The C++ layer calls it through `graphics3d::CameraControl3DClient` and implements it through `graphics3d::CameraControl3DProvider`.

In Lua: A script that moves a camera by rules of its own sets the camera in its `update`, so no script implements a kind of control, and `graphics3d.newCameraControl` makes the ones of plugins by their names.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `create(pose: struct<Pose>, options: struct<Options>)` | `u64` | `frame` | `invalid`, `failed`, `unsupported` | Makes a control for a camera. Fails with `invalid` for settings that the kind does not take. |
| `attach(control: u64, pose: struct<Pose>)` | Nothing | `frame` | `failed`, `unsupported` | Takes a new place and turn of the camera of a control as its own, such as after the app placed the camera. |
| `shiftOrigin(control: u64, offset: dvec3)` | Nothing | `frame` | `failed`, `unsupported` | Moves the points of the world that a control keeps, such as its position, to an origin moved by the offset, so each one becomes smaller by it, as the origin of a tree of 3D nodes moves. |
| `update(control: u64, pose: struct<Pose>, input: struct<Input>, deltaTime: f32)` | `struct<Pose>` | `frame` | `failed`, `unsupported` | Moves the camera of a control by the input of the frame. |
| `destroy(control: u64)` | Nothing | `frame` | None | Lets go of a control that its app no longer holds. |

#### The struct `CameraControl3D.Options` of graphics3d

What an app asks of a new control.

| Field | Type | Description |
| --- | --- | --- |
| `settings` | `string` | The settings that the app gives the control, a JSON object whose keys belong to the kind. |

#### The struct `CameraControl3D.Pose` of graphics3d

What a control moves of a camera.

| Field | Type | Description |
| --- | --- | --- |
| `position` | `vec3` | The position in meters. |
| `rotation` | `quat` | The turn, which looks along its negative z axis. |
| `fieldOfView` | `f32` | The field of view of a perspective camera in radians. |

#### The struct `CameraControl3D.Input` of graphics3d

The input of a frame, gathered from the mouse, the touch, the keyboard and the gamepad as the controls of the engine take it.

| Field | Type | Description |
| --- | --- | --- |
| `rotate` | `vec2` | The turn in points of the screen, as a pointer drags it. |
| `pan` | `vec2` | The pan in points of the screen. |
| `zoom` | `f32` | The steps of zoom, positive toward what the camera looks at. |
| `move` | `vec3` | The move along the right, up and back axes of the camera, from -1 to 1 each. |
| `roll` | `f32` | The roll to the right of the camera, from -1 to 1. |
| `focused` | `bool` | Whether the zoom goes toward a point of the view instead of the target. |
| `focus` | `vec2` | The point that the zoom goes toward, from (0, 0) at the top-left of the view to (1, 1) at its bottom-right, which counts only while `focused` is on. |
| `aspect` | `f32` | The width of the view divided by its height, which counts only while `focused` is on. |
| `fast` | `bool` | Whether the person asks to go faster. |
| `reducedMotion` | `bool` | Whether the system asks for less motion. |
| `targeted` | `bool` | Whether the app gives the control something to look at or follow. |
| `target` | `vec3` | The point to look at or follow in meters, which counts only while `targeted` is on. |

### `haylen.graphics3d.Antialiasings3D`

A registry service. The antialiasing methods of plugins, which the 3D views whose cameras name them run in place of the built-in ones, until they are removed or their owners end. The C++ layer calls it through `graphics3d::Antialiasings3DClient` and implements it through `graphics3d::Antialiasings3DProvider`.

In Lua: An antialiasing of a plugin records the commands of the graphics API through `haylen.gpu.NativeInterop`, which no script reaches, and scripts pick a method by its name in the `antialiasing` of a camera.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `add(name: string, method: object<Antialiasing3D>, owner: owner)` | `handle<Antialiasing3D>` | `frame` | `invalid`, `stale` | Adds a method under a name that the `antialiasing` of a camera names, until its owner ends or it is removed. Fails with `invalid` for an empty name or a name that another method has. |
| `remove(method: handle<Antialiasing3D>)` | Nothing | `frame` | `stale` | Removes a method. |

### `haylen.graphics3d.BehaviorOperations3D`

A registry service. The operations that the nodes of the behavior graphs of models run for the glTF extensions that plugins implement, beside those of `KHR_interactivity`, `KHR_node_selectability` and `KHR_node_hoverability` that the engine runs itself. The C++ layer calls it through `graphics3d::BehaviorOperations3DClient` and implements it through `graphics3d::BehaviorOperations3DProvider`.

In Lua: the module `haylen.graphics3d` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `add(extension: string, name: string, operation: object<BehaviorOperation3D>, owner: owner)` | `handle<BehaviorOperation3D>` | `frame` | `invalid`, `stale` | Adds an operation of a glTF extension until its owner ends or it is removed. The graphs that start later run it, and a graph that runs keeps the operations it started with. |
| `remove(operation: handle<BehaviorOperation3D>)` | Nothing | `frame` | `stale` | Removes an operation, whose nodes then do nothing in the graphs that still run them. |

### `haylen.graphics3d.CameraControls3D`

A registry service. The kinds of camera control that plugins add by name, such as the dolly of a film set or the camera of a kind of vehicle, which an app makes beside the orbit, the fly, the follow and the rail of the engine. The C++ layer calls it through `graphics3d::CameraControls3DClient` and implements it through `graphics3d::CameraControls3DProvider`.

In Lua: the module `haylen.graphics3d` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `add(name: string, control: object<CameraControl3D>, owner: owner)` | `handle<CameraControl3D>` | `frame` | `invalid`, `stale` | Adds a kind of control under a name and an owner, whose end removes it. |
| `remove(control: handle<CameraControl3D>)` | Nothing | `frame` | `stale` | Removes a kind, whose controls then move their cameras no more. |
| `find(name: string)` | `object<CameraControl3D>` | `frame` | `notFound` | Finds the kind of a name. |

### `haylen.graphics3d.Materials3D`

A singleton service. The materials of plugins, each one how a surface of a mesh draws, kept until it is released or its owner ends, which the passes of `Passes3D` draw with. A material with a surface shader of its own draws through it in place of the standard surface, with the values that `set` gives its uniforms. The C++ layer calls it through `graphics3d::Materials3DClient` and implements it through `graphics3d::Materials3DProvider`.

In Lua: Scripts make materials and post materials with `graphics3d.newMaterial` and `graphics3d.newPostMaterial` and add them with `graphics3d.addPostEffect`, `graphics3d.addToneMapping` and `graphics3d.addPass`, which reach the 3D renderer itself.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `create(owner: owner, options: struct<Options>)` | `handle<Material3D>` | `frame` | `invalid`, `unsupported` | Makes a material, kept until it is released or the owner ends. |
| `release(material: handle<Material3D>)` | Nothing | `frame` | `stale` | Lets go of a material. A pass that draws with it keeps it while the pass lasts. |
| `set(material: handle<Material3D>, name: string, values: list<f32>)` | Nothing | `frame` | `stale`, `invalid` | Sets a uniform of the shader of a material by name: one number fills a `float` or an `int`, two a `vec2`, three a `vec3`, four a `vec4`, and every number at once an array or a matrix in column order. |

#### The enum `Materials3D.Model` of graphics3d

How light reaches a surface.

| Value | Description |
| --- | --- |
| `lit` | The lights of the view light it. |
| `unlit` | It shows its color as it is. |
| `lambert` | A matte surface that the lights reach by their diffuse light alone, cheap to draw. |
| `blinnPhong` | A matte surface with a highlight, cheap to draw. |
| `toon` | The lights step into flat bands with a hard highlight. |
| `hair` | The lights show the two shifted highlights of the strands of hair. |
| `shadowOnly` | It shows only the shadows that fall on it, over what lies behind it. |
| `normal` | It shows its normal in the world. |
| `depth` | It shows its distance along the camera, white near and black far. |
| `distance` | It shows its distance from the camera, white near and black far. |

#### The enum `Materials3D.AlphaMode` of graphics3d

How the alpha of a surface draws, which also picks the queue it draws in.

| Value | Description |
| --- | --- |
| `opaque` | The surface ignores its alpha. |
| `mask` | The surface draws only where its alpha reaches the cutoff. |
| `hashed` | The surface draws each point where its alpha passes a threshold of noise that stays on the surface. |
| `blend` | The surface draws over what lies behind it, sorted from back to front. |

#### The enum `Materials3D.Blend` of graphics3d

How a blended surface lays its light over what lies behind it.

| Value | Description |
| --- | --- |
| `normal` | Over what lies behind it by its alpha. |
| `additive` | Added to what lies behind it. |
| `subtractive` | Taken away from what lies behind it. |
| `multiply` | Multiplied with what lies behind it where its alpha covers it. |
| `premultiplied` | Over what lies behind it, with light that is already multiplied by its alpha. |
| `custom` | By the blend equation of the material. |

#### The enum `Materials3D.ContourUnit` of graphics3d

What the width of the contour of a material counts.

| Value | Description |
| --- | --- |
| `meters` | Meters of the mesh, scaled with its instance, so the line thins with the distance. |
| `points` | Points of the screen, so the line keeps one width at every distance. |

#### The enum `Materials3D.DepthTest` of graphics3d

Which depth that a view holds lets a point of a surface draw.

| Value | Description |
| --- | --- |
| `nearer` | A depth farther than the point. |
| `nearerOrEqual` | A depth farther than the point or as far. |
| `equal` | A depth exactly as far as the point. |
| `farther` | A depth nearer than the point. |
| `fartherOrEqual` | A depth nearer than the point or as near. |
| `notEqual` | A depth that differs from the one of the point. |
| `always` | Any depth. |
| `never` | No depth. |

#### The enum `Materials3D.BlendFactor` of graphics3d

What a blend multiplies the light of a surface or what lies behind it by. A material holds no blend color, so it refuses the two factors of the blend color.

| Value | Description |
| --- | --- |
| `zero` | Zero. |
| `one` | One. |
| `sourceColor` | The light of the surface. |
| `oneMinusSourceColor` | One minus the light of the surface. |
| `sourceAlpha` | The alpha of the surface. |
| `oneMinusSourceAlpha` | One minus the alpha of the surface. |
| `destinationColor` | What lies behind the surface. |
| `oneMinusDestinationColor` | One minus what lies behind the surface. |
| `destinationAlpha` | The alpha behind the surface. |
| `oneMinusDestinationAlpha` | One minus the alpha behind the surface. |
| `sourceAlphaSaturated` | The smaller of the alpha of the surface and one minus the alpha behind it. |
| `blendColor` | The blend color. |
| `oneMinusBlendColor` | One minus the blend color. |

#### The enum `Materials3D.BlendOperation` of graphics3d

How a blend combines the light of a surface with what lies behind it, each multiplied by its factor.

| Value | Description |
| --- | --- |
| `add` | The sum of both. |
| `subtract` | The surface minus what lies behind it. |
| `reverseSubtract` | What lies behind minus the surface. |
| `minimum` | The smaller of both. |
| `maximum` | The larger of both. |

#### The enum `Materials3D.CompareFunction` of graphics3d

Which stencil of a pixel lets a surface draw, with the reference of the surface on the left of the comparison.

| Value | Description |
| --- | --- |
| `never` | No stencil. |
| `less` | A stencil that the reference is less than. |
| `equal` | A stencil equal to the reference. |
| `lessEqual` | A stencil that the reference is less than or equal to. |
| `greater` | A stencil that the reference is greater than. |
| `notEqual` | A stencil that differs from the reference. |
| `greaterEqual` | A stencil that the reference is greater than or equal to. |
| `always` | Any stencil. |

#### The enum `Materials3D.StencilOperation` of graphics3d

What becomes of the stencil of a pixel.

| Value | Description |
| --- | --- |
| `keep` | It stays as it is. |
| `zero` | It becomes 0. |
| `replace` | It becomes the reference. |
| `incrementClamp` | It grows by one, up to 255. |
| `decrementClamp` | It shrinks by one, down to 0. |
| `invert` | Each of its bits turns over. |
| `incrementWrap` | It grows by one, and 255 becomes 0. |
| `decrementWrap` | It shrinks by one, and 0 becomes 255. |

#### The struct `Materials3D.BlendEquation` of graphics3d

The factors and operations that a material of the blend `custom` blends by, on the light of the surface multiplied by its alpha.

| Field | Type | Description |
| --- | --- | --- |
| `colorOperation` | `enum<BlendOperation>` | How the colors combine. |
| `sourceColor` | `enum<BlendFactor>` | What the color of the surface is multiplied by. |
| `destinationColor` | `enum<BlendFactor>` | What the color behind the surface is multiplied by. |
| `alphaOperation` | `enum<BlendOperation>` | How the alphas combine. |
| `sourceAlpha` | `enum<BlendFactor>` | What the alpha of the surface is multiplied by. |
| `destinationAlpha` | `enum<BlendFactor>` | What the alpha behind the surface is multiplied by. |

#### The struct `Materials3D.ColorWrite` of graphics3d

The channels of the image of a view that a surface writes.

| Field | Type | Description |
| --- | --- | --- |
| `red` | `bool` | Whether the surface writes the red channel. |
| `green` | `bool` | Whether the surface writes the green channel. |
| `blue` | `bool` | Whether the surface writes the blue channel. |
| `alpha` | `bool` | Whether the surface writes the alpha channel. |

#### The struct `Materials3D.StencilFace` of graphics3d

The stencil test of the faces of one side of a surface and what it does to the stencil.

| Field | Type | Description |
| --- | --- | --- |
| `compare` | `enum<CompareFunction>` | Which stencil lets the surface draw. |
| `fail` | `enum<StencilOperation>` | What becomes of the stencil where the comparison fails. |
| `depthFail` | `enum<StencilOperation>` | What becomes of the stencil where the comparison passes and the test of depth fails. |
| `pass` | `enum<StencilOperation>` | What becomes of the stencil where the surface draws. |

#### The struct `Materials3D.Stencil` of graphics3d

The stencil that a surface tests and writes in its views, a number from 0 to 255 beside the depth of each pixel, which is 0 as a view begins.

| Field | Type | Description |
| --- | --- | --- |
| `enabled` | `bool` | Whether the surface tests and writes the stencil, and the other fields are read only then. |
| `front` | `struct<StencilFace>` | The test and the operations of the front faces. |
| `back` | `struct<StencilFace>` | The test and the operations of the back faces, read only when `separatesBack` is true. |
| `separatesBack` | `bool` | Whether the back faces take a test and operations of their own instead of those of the front faces. |
| `reference` | `u32` | The number that the comparison and the operation `replace` read, from 0 to 255. |
| `readMask` | `u32` | The bits of the reference and of the stencil that the comparison reads, from 0 to 255. |
| `writeMask` | `u32` | The bits of the stencil that the operations write, from 0 to 255. |

#### The struct `Materials3D.Options` of graphics3d

How a material draws.

| Field | Type | Description |
| --- | --- | --- |
| `shader` | `bytes` | A `.shader` package compiled from a source that includes `haylen/3d/surface3d.glsl` or `haylen/3d/raw3d.glsl`, or no bytes for the standard surface. |
| `model` | `enum<Model>` | How light reaches the surface. |
| `baseColor` | `color` | The base color of the standard surface. |
| `metallic` | `f32` | How metallic the standard surface is, from 0 to 1. |
| `roughness` | `f32` | How rough the standard surface is, from 0 to 1. |
| `emissiveColor` | `color` | The color of the light that the surface gives off. |
| `emissiveStrength` | `f32` | The strength that multiplies the emissive color, 0 or more. |
| `alphaMode` | `enum<AlphaMode>` | How the alpha of the surface draws. |
| `alphaCutoff` | `f32` | The alpha from 0 to 1 that a masked surface draws from. |
| `doubleSided` | `bool` | Whether the back faces of the surface draw too. |
| `singlePass` | `bool` | Whether a double-sided blended surface draws both of its faces in one draw, for a surface that never covers itself, such as a flat sheet. |
| `blend` | `enum<Blend>` | How a blended surface lays its light over what lies behind it, which a surface of another alpha mode keeps `normal`. |
| `blendEquation` | `struct<BlendEquation>` | The equation that the blend `custom` blends by. |
| `depthTest` | `enum<DepthTest>` | The test of depth of the surface in every pass of a view that draws it. |
| `depthBias` | `f32` | How many of the smallest steps of depth of the view move the surface toward the camera. |
| `depthBiasSlope` | `f32` | How far the surface moves toward the camera for each step of its slope. |
| `colorWrite` | `struct<ColorWrite>` | The channels of the image of a view that the surface writes, each one that the plugin sets to true. |
| `stencil` | `struct<Stencil>` | The stencil that the surface tests and writes in its views. |
| `renderOrder` | `i32` | The order of the surface among the surfaces of its queue, from -128 to 127, lowest first. |
| `shells` | `i32` | How many times a surface shader that draws in shells, such as fur, draws the surface from the skin outward, from 1 to 64, and 0 for one. |
| `tags` | `list<string>` | The names that the passes of `Passes3D` pick the surfaces they draw by. |
| `flatShading` | `bool` | Whether a lit surface shows each face with the normal of its plane. |
| `dither` | `bool` | Whether the light of the surface takes a noise of one step of a byte, which hides the bands of a smooth gradient. |
| `reactive` | `bool` | Whether a blended surface writes its alpha into the reactive mask of its view, which tells an upscaler where the light of a pixel changes without the motion of the surfaces behind it. |
| `contourWidth` | `f32` | The width of the line that the back faces of the mesh draw around the surface and along the edges of its parts, and 0 for no line. |
| `contourUnit` | `enum<ContourUnit>` | What the width of the line counts. |
| `contourColor` | `color` | The color of the line, which no light changes. |
| `wireframeWidth` | `f32` | The width in points of the screen of the lines along the edges of the triangles of a mesh with barycentric coordinates, and 0 for no lines. |
| `wireframeColor` | `color` | The color of the lines of the wireframe with its alpha, which no light changes. |
| `wireframeOnly` | `bool` | Whether the wireframe draws alone, from both sides, without the surface and its shadows. |

### `haylen.graphics3d.Parameters3D`

A singleton service. The parameters of the scene, numbers that many materials share, kept by the name of a collection and the name of a uniform. The uniform block `scene_<collection>` of a surface shader, a raw shader or a post material reads its collection in every view from the next frame, such as the wind of `scene_wind`. The C++ layer calls it through `graphics3d::Parameters3DClient` and implements it through `graphics3d::Parameters3DProvider`.

In Lua: Scripts set the parameters of the scene with `graphics3d.setParameters` and those of the views with `camera:updateParameters`, which reach the 3D renderer itself.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `set(collection: string, uniform: string, values: list<f32>)` | Nothing | `frame` | `invalid` | Sets a uniform of a collection, which starts with its first uniform, while the other uniforms keep their values: one number fills a `float` or an `int`, two a `vec2`, three a `vec3`, four a `vec4`, and every number at once an array or a matrix in column order. |
| `remove(collection: string)` | `bool` | `frame` | None | Takes a collection away, so the blocks that read it hold zeros. |

### `haylen.graphics3d.Passes3D`

A singleton service. The passes that plugins add, which every view draws: the mesh instances whose layers share a bit with the layers of a pass draw once more with the material of the pass in place of their own, among the surfaces of the view, as a shell, a coat or a second look does, or over every surface without a test of depth, as a silhouette that shows through walls does. The C++ layer calls it through `graphics3d::Passes3DClient` and implements it through `graphics3d::Passes3DProvider`.

In Lua: Scripts make materials and post materials with `graphics3d.newMaterial` and `graphics3d.newPostMaterial` and add them with `graphics3d.addPostEffect`, `graphics3d.addToneMapping` and `graphics3d.addPass`, which reach the 3D renderer itself.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `add(name: string, options: struct<Options>, owner: owner)` | `handle<Pass3D>` | `frame` | `invalid`, `stale`, `unsupported` | Adds a pass under a name until its owner ends or it is removed. |
| `remove(pass: handle<Pass3D>)` | Nothing | `frame` | `stale` | Removes a pass. |

#### The enum `Passes3D.Point` of graphics3d

Where a pass draws in the frame of a view.

| Value | Description |
| --- | --- |
| `surfaces` | Among the surfaces of the view, in the queue that the alpha mode of its material picks. |
| `overlay` | Over every surface of the view without a test of depth, sorted from back to front. |

#### The struct `Passes3D.Options` of graphics3d

How a pass draws.

| Field | Type | Description |
| --- | --- | --- |
| `material` | `handle<Material3D>` | The material of `Materials3D` that the pass draws with, which the pass keeps while it lasts. |
| `point` | `enum<Point>` | Where the pass draws. |
| `layers` | `u32` | The bits of the layers of the mesh instances that the pass draws, at least one. |
| `tags` | `list<string>` | The tags of the materials whose submeshes the pass draws, or none for every submesh of the instances of its layers. |

### `haylen.graphics3d.PostEffects3D`

A singleton service. The effects of the post chain that plugins add, each a shader that runs at a stage of the chain of the views whose cameras name it in `post.effects`, such as a vignette or scanlines at the stage of the display or a glow made of passes on smaller images. The C++ layer calls it through `graphics3d::PostEffects3DClient` and implements it through `graphics3d::PostEffects3DProvider`.

In Lua: Scripts make materials and post materials with `graphics3d.newMaterial` and `graphics3d.newPostMaterial` and add them with `graphics3d.addPostEffect`, `graphics3d.addToneMapping` and `graphics3d.addPass`, which reach the 3D renderer itself.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `add(name: string, options: struct<Options>, owner: owner)` | `handle<PostEffect3D>` | `frame` | `invalid`, `unsupported` | Adds an effect under a name until its owner ends or it is removed. |
| `remove(effect: handle<PostEffect3D>)` | Nothing | `frame` | `stale` | Removes an effect. |
| `set(effect: handle<PostEffect3D>, name: string, values: list<f32>)` | Nothing | `frame` | `stale`, `invalid` | Sets a uniform of the shader of a effect by name: one number fills a `float` or an `int`, two a `vec2`, three a `vec3`, four a `vec4`, and every number at once an array or a matrix in column order. |

#### The enum `PostEffects3D.Stage` of graphics3d

Where an effect runs in the post chain of a view.

| Value | Description |
| --- | --- |
| `scene` | On the light of the scene before the antialiasing gathers it, as light that the air of the scene scatters needs. |
| `lens` | On the light that the antialiasing returns, as the effects of the lens do. |
| `display` | On the colors of the display after the tone mapping and the grading, as a vignette or the scanlines of a screen want. |
| `output` | On the colors that the view writes into its destination, as a dither or the palette of a screen want. |

#### The struct `PostEffects3D.Pass` of graphics3d

A pass of an effect, which reads the image of the pass before it, the first one the image of the view, while the last one draws the result at the size of the view.

| Field | Type | Description |
| --- | --- | --- |
| `features` | `list<string>` | The features of the variant of the program that the pass draws, as the source declares them with `@feature` and `@variants`. |
| `scale` | `u32` | The number from 1 to 16 that divides the size of the view into the size of the image of the pass, rounded up, which is 1 for the last pass. |

#### The struct `PostEffects3D.Options` of graphics3d

How an effect runs.

| Field | Type | Description |
| --- | --- | --- |
| `shader` | `bytes` | A `.shader` package compiled from a source that includes `haylen/3d/post3d.glsl` and declares one program, whose uniforms take their values through `set`. |
| `stage` | `enum<Stage>` | Where the effect runs. |
| `passes` | `list<struct<Pass>>` | The passes of the effect, or none for one pass of the program itself. |

### `haylen.graphics3d.ToneMappings3D`

A singleton service. The tone mappings that plugins add, each a shader that maps the light of the views whose cameras name it to the colors of the display. The C++ layer calls it through `graphics3d::ToneMappings3DClient` and implements it through `graphics3d::ToneMappings3DProvider`.

In Lua: Scripts make materials and post materials with `graphics3d.newMaterial` and `graphics3d.newPostMaterial` and add them with `graphics3d.addPostEffect`, `graphics3d.addToneMapping` and `graphics3d.addPass`, which reach the 3D renderer itself.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `add(name: string, shader: bytes, owner: owner)` | `handle<ToneMapping3D>` | `frame` | `invalid` | Adds a tone mapping under a name until its owner ends or it is removed. |
| `remove(toneMapping: handle<ToneMapping3D>)` | Nothing | `frame` | `stale` | Removes a tone mapping. |

## The context input

The input of the player, which the built-in plugin `haylen.input` provides: the devices that plugins add, such as a wheel, a pedal, a pen or a controller of a port, each with the controls that the paths of the input name, such as `<wheel>/steer`, and the filters that take input before the UI and the app read it, the recognizers of gestures, the sets of the glyphs of the controls, and the users of a local multiplayer app with the devices that each one holds.

The Lua modules that bind the context through its clients, whose names follow the verbs of the Lua API: `haylen.input`.

#### The enum `ControlKind` of input

What a control of a device reports, which says how many numbers of its value it uses.

| Value | Description |
| --- | --- |
| `button` | A button, whose first number is 1 while it is down and 0 once it is let go, or how far it is pressed between them. |
| `axis` | An axis, such as a pedal or a dial, whose first number is its position. |
| `vector2` | Two axes that move together, such as a stick, in its first two numbers. |
| `vector3` | Three axes that move together, such as the rotation of a sensor, in its first three numbers. |

#### The enum `EventType` of input

The kind of an input of the player that a filter receives.

| Value | Description |
| --- | --- |
| `keyDown` | A key went down, or repeats while it is held. |
| `keyUp` | A key went up. |
| `character` | A key typed a character. |
| `mouseDown` | A mouse button went down. |
| `mouseUp` | A mouse button went up. |
| `mouseMove` | The mouse moved. |
| `mouseScroll` | The wheel or the trackpad scrolled. |
| `mouseEnter` | The pointer entered the window. |
| `mouseLeave` | The pointer left the window. |
| `touchBegan` | A finger touched the screen. |
| `touchMoved` | A finger moved. |
| `touchEnded` | A finger left the screen. |
| `touchCancelled` | The system took a finger away from the app. |
| `rotary` | The crown or the bezel of a watch turned. |

#### The enum `TouchPhase` of input

Where a finger is in its touch.

| Value | Description |
| --- | --- |
| `began` | The finger touched the screen in this frame. |
| `moved` | The finger moved in this frame. |
| `stationary` | The finger stayed where it was in this frame. |
| `ended` | The finger left the screen in this frame. |
| `cancelled` | The system took the finger in this frame, such as for a gesture of its own. |

#### The enum `GamepadLabels` of input

How a gamepad labels its face buttons, by their layout, which glyphs and prompts pick their pictures from, while bindings keep naming the buttons by their place.

| Value | Description |
| --- | --- |
| `unknown` | The layout is not known. |
| `letters` | Letters with A at the bottom and B on the right. |
| `swappedLetters` | Letters with B at the bottom and A on the right. |
| `shapes` | Shapes, such as a cross at the bottom. |

### `haylen.input.Device`

An interface. A device that a plugin adds, which receives what the app sends it. The C++ layer calls it through `input::DeviceClient` and implements it through `input::DeviceProvider`.

In Lua: the module `haylen.input` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `rumble(low: f32, high: f32, seconds: f32)` | Nothing | `frame` | `unsupported`, `failed` | Runs the motors of the device for a while, where both motors at 0 stop them. |

### `haylen.input.Filter`

An interface. A filter that a plugin adds, which hears the input of the player as it arrives, before the input, the UI and the app read it, and takes what it handles itself. The C++ layer calls it through `input::FilterClient` and implements it through `input::FilterProvider`.

In Lua: the module `haylen.input` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `filter(input: struct<Input>)` | `bool` | `frame` | `unsupported`, `failed` | Hears one input and answers whether the filter takes it. A filter that takes a key, a mouse button or a finger as it goes down keeps it, so the moves and the release of that press reach that filter alone. |

#### The struct `Filter.Input` of input

One input of the player, with the positions in the units of the design of the app, or in the points of a display that a plugin provides.

| Field | Type | Description |
| --- | --- | --- |
| `type` | `enum<EventType>` | The kind of the input. |
| `key` | `string` | The name of the key of a key event, such as `space`, or an empty text. |
| `repeat` | `bool` | Whether a key down repeats a key that is held. |
| `shift` | `bool` | Whether a shift key is held. |
| `control` | `bool` | Whether a control key is held. |
| `alt` | `bool` | Whether an alt or option key is held. |
| `super` | `bool` | Whether a command, Windows or super key is held. |
| `character` | `u32` | The code point that a character event typed, or 0. |
| `button` | `string` | The name of the button of a mouse button event, such as `left`, or an empty text. |
| `position` | `vec2` | Where the pointer or the finger is. |
| `delta` | `vec2` | How far the mouse moved since its last move. |
| `scroll` | `vec2` | How far a scroll moves, positive up and to the left. |
| `precise` | `bool` | Whether a scroll comes in the points of a precise device, such as a trackpad, instead of steps of a wheel. |
| `rotation` | `f32` | How far a rotary input turned, in steps of the device, positive clockwise. |
| `touch` | `u64` | The id of the finger of a touch event, which stays the same while the finger is on the screen. |
| `display` | `string` | The display that a plugin provides and that received the input, or an empty text for the window of the app. |

### `haylen.input.Trigger`

An interface. A trigger that a plugin implements, which decides in each update whether the bindings of an action press it. The map keeps one number for each action between the updates, which the trigger reads and writes, so a trigger keeps no state of its own. The C++ layer calls it through `input::TriggerClient` and implements it through `input::TriggerProvider`.

In Lua: A trigger runs for each action that names it in every update of every action map, so scripts implement none.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `press(frame: struct<Frame>)` | `struct<Press>` | `frame` | `failed`, `unsupported` | Decides whether the bindings of an action press it in an update. |

#### The struct `Trigger.Frame` of input

What the bindings of an action did in one update.

| Field | Type | Description |
| --- | --- | --- |
| `action` | `string` | The name of the action. |
| `bound` | `bool` | Whether a binding of the action is down. |
| `boundSeconds` | `f32` | The seconds that the bindings stayed down, or stayed down last when they are up. |
| `frameSeconds` | `f32` | The seconds of the frame. |
| `seconds` | `f32` | The `seconds` of the trigger in the action map. |
| `memory` | `f64` | The number that the trigger kept for the action in the update before, 0 at first. |

#### The struct `Trigger.Press` of input

What the trigger decided.

| Field | Type | Description |
| --- | --- | --- |
| `down` | `bool` | Whether the action is down. |
| `memory` | `f64` | The number that the map keeps for the action until the next update. |

### `haylen.input.ActionSource`

An interface. A source of an action that a plugin implements, which the input reads once in each frame before the action maps update. The C++ layer calls it through `input::ActionSourceClient` and implements it through `input::ActionSourceProvider`.

In Lua: Scripts set the values of their actions through the virtual input of `haylen.input`, so they implement no source.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `read()` | `struct<Reading>` | `frame` | `failed` | Reads the action for the frame. |

#### The struct `ActionSource.Reading` of input

What a source reads in a frame.

| Field | Type | Description |
| --- | --- | --- |
| `value` | `f32` | The value of a button or an axis action. |
| `vector` | `vec2` | The vector of a vector action. |

### `haylen.input.Recognizer`

An interface. A recognizer of gestures that a plugin implements, which reads the fingers and the mouse of each frame and emits the gestures it recognizes through `haylen.input.Recognizers`. The C++ layer calls it through `input::RecognizerClient` and implements it through `input::RecognizerProvider`.

In Lua: the module `haylen.input` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `update(frame: struct<Frame>)` | Nothing | `frame` | `unsupported`, `failed` | Reads the input of a frame in the stage `haylen.stage.input` and emits the gestures that it recognizes in that frame. |
| `cancel()` | Nothing | `frame` | `failed` | Drops what the recognizer tracks without recognizing it, when the window loses the focus or the app leaves the foreground. |

#### The struct `Recognizer.Finger` of input

A finger on the screen.

| Field | Type | Description |
| --- | --- | --- |
| `id` | `u64` | The id of the finger, which stays the same while it touches. |
| `position` | `vec2` | Where the finger is, in the units of the design of the app. |
| `start` | `vec2` | Where the finger touched the screen, in the units of the design of the app. |
| `phase` | `enum<TouchPhase>` | Where the finger is in its touch. |
| `duration` | `f32` | The seconds since the finger touched the screen. |

#### The struct `Recognizer.Frame` of input

The input of a frame that a recognizer reads.

| Field | Type | Description |
| --- | --- | --- |
| `seconds` | `f32` | The seconds since the last frame. |
| `fingers` | `list<struct<Finger>>` | The fingers on the screen, in the order they touched it. |
| `mouseDown` | `bool` | Whether the left mouse button is down. |
| `mousePosition` | `vec2` | Where the mouse is, in the units of the design of the app. |

### `haylen.input.GlyphSet`

An interface. A set of glyphs that a plugin implements, the pictures of the controls of the devices it knows, such as the buttons of the gamepads of a console or the keys of a keyboard in the art of an app, which prompts show for the bindings of the actions. The C++ layer calls it through `input::GlyphSetClient` and implements it through `input::GlyphSetProvider`.

In Lua: the module `haylen.input` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `find(request: struct<Request>)` | `string` | `frame` | `unsupported`, `failed` | Returns the picture of a control. |

#### The struct `GlyphSet.Request` of input

The control whose glyph a prompt shows.

| Field | Type | Description |
| --- | --- | --- |
| `binding` | `string` | The binding that names the control, such as `button:south`, `key:space` or `<wheel>/horn`. |
| `gamepad` | `u32` | The gamepad that the prompt shows the control of, from 1, or 0 for none. |
| `labels` | `enum<GamepadLabels>` | How that gamepad labels its face buttons. |
| `gamepadName` | `string` | The name of that gamepad, or an empty text without one. |

### `haylen.input.VirtualGamepad`

An interface. A virtual gamepad that a plugin adds, which receives the rumbles that the app sends it. The C++ layer calls it through `input::VirtualGamepadClient` and implements it through `input::VirtualGamepadProvider`.

In Lua: the module `haylen.input` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `rumble(low: f32, high: f32, seconds: f32)` | Nothing | `frame` | `unsupported`, `failed` | Runs the motors of the gamepad for a while, where both motors at 0 stop them. |

### `haylen.input.Devices`

A registry service. The devices that plugins add under a layout, which the paths of the input name, such as `wheel` in `<wheel>/steer`. A plugin writes the values of the controls of its device from any thread, and the app reads them from the next stage `haylen.stage.input` on. The C++ layer calls it through `input::DevicesClient` and implements it through `input::DevicesProvider`.

In Lua: the module `haylen.input` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `add(device: object<Device>, description: struct<Description>, owner: owner)` | `handle<Device>` | `frame` | `invalid`, `stale`, `unsupported` | Adds a device under an owner, whose end removes it, and the app reads it from the next stage `haylen.stage.input` on with every control at 0. |
| `remove(device: handle<Device>)` | Nothing | `frame` | `stale` | Removes a device, which the app stops reading from the next stage `haylen.stage.input` on. |
| `write(device: handle<Device>, values: list<struct<Value>>)` | Nothing | `any` | `invalid`, `stale`, `unsupported` | Writes the values of controls of a device, which the app reads from the next stage `haylen.stage.input` on, while the controls that the call leaves out keep their values. |
| `rumble(device: handle<Device>, low: f32, high: f32, seconds: f32)` | Nothing | `frame` | `invalid`, `stale`, `unsupported`, `failed` | Runs the motors of a device for a while, where both motors at 0 stop them. |

#### The struct `Devices.Control` of input

A control of a device.

| Field | Type | Description |
| --- | --- | --- |
| `name` | `string` | The name of the control in the paths of the input, a word in camel case such as `steer`, which no other control of the device takes. |
| `kind` | `enum<ControlKind>` | What the control reports. |

#### The struct `Devices.Description` of input

What a device is and the controls it has.

| Field | Type | Description |
| --- | --- | --- |
| `layout` | `string` | The layout of the device in the paths of the input, a word in camel case such as `wheel`, which every device of the same layout shares. |
| `name` | `string` | The name of the device that people read, such as the name of its product. |
| `controls` | `list<struct<Control>>` | The controls of the device, at least one. |

#### The struct `Devices.Value` of input

The value of one control of a device.

| Field | Type | Description |
| --- | --- | --- |
| `control` | `u32` | The place of the control in the controls of the description of the device. |
| `value` | `vec4` | The value of the control, in as many of its numbers as the kind of the control uses. |

### `haylen.input.Filters`

A registry service. The filters that plugins add, which hear the input of the player as it arrives, in the order they were added, before the input, the UI and the app read it, such as a plugin that turns the keys of a remote into commands of its own. The edits of native text fields reach their fields, and gamepads and the devices of plugins are read as state, so filters never receive them. The C++ layer calls it through `input::FiltersClient` and implements it through `input::FiltersProvider`.

In Lua: the module `haylen.input` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `add(filter: object<Filter>, owner: owner)` | `handle<Filter>` | `frame` | `stale` | Adds a filter under an owner, whose end removes it, after the filters that are already there. |
| `remove(filter: handle<Filter>)` | Nothing | `frame` | `stale` | Removes a filter. The presses it took stay away from the app until they are released. |

### `haylen.input.Users`

A singleton service. The players of a local multiplayer app, each paired with the devices that only that player uses: the keyboard, the mouse and one gamepad, which no other user holds, and the virtual controls under a prefix of its own. Each user reads its devices through an action map of its own, which follows its pairing. A user whose gamepad disconnects is lost until a gamepad connects at the same place again. Users and gamepads count from 1. The C++ layer calls it through `input::UsersClient` and implements it through `input::UsersProvider`.

In Lua: the module `haylen.input` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `add(pairing: struct<Pairing>, owner: owner)` | `u32` | `frame` | `invalid`, `stale`, `unsupported` | Adds a user paired with its devices under an owner, whose end removes it. |
| `pair(user: u32, pairing: struct<Pairing>)` | Nothing | `frame` | `invalid`, `stale`, `unsupported` | Pairs a user with other devices, which its action map reads from the next update of the actions on. |
| `remove(user: u32)` | Nothing | `frame` | None | Removes a user, which lets go of its devices. A user that is gone already changes nothing. |
| `getGamepadUser(gamepad: u32)` | `u32` | `frame` | None | Returns the user paired with a gamepad. |
| `isLost(user: u32)` | `bool` | `frame` | `stale` | Tells whether the gamepad of a user is disconnected. |

#### The struct `Users.Pairing` of input

The devices of a user.

| Field | Type | Description |
| --- | --- | --- |
| `keyboard` | `bool` | Whether the user reads the keyboard. |
| `mouse` | `bool` | Whether the user reads the mouse. |
| `gamepad` | `u32` | The gamepad of the user, from 1, or 0 for none. |
| `virtualControls` | `bool` | Whether the user reads the virtual controls, such as the touch controls of the UI. |
| `virtualPrefix` | `string` | The text in front of the names of the virtual controls that the user reads, so two touch layouts on one screen drive two users, or an empty text for the names as they are. |

#### The event `Users.UserDeviceLost` of input

The gamepad of a user disconnected, in the stage `haylen.stage.input` of the frame that it left.

| Field | Type | Description |
| --- | --- | --- |
| `user` | `u32` | The user. |
| `gamepad` | `u32` | The gamepad that left. |

#### The event `Users.UserDeviceRegained` of input

A gamepad connected again where the gamepad of a lost user was, in the stage `haylen.stage.input` of the frame that it came back.

| Field | Type | Description |
| --- | --- | --- |
| `user` | `u32` | The user. |
| `gamepad` | `u32` | The gamepad that came back. |

### `haylen.input.Triggers`

A registry service. The triggers that plugins add, which turn the bindings of a button action into its presses next to the triggers of the engine, such as a charge that presses once the bindings stayed down and then let go. An action of an action map names an added trigger by its name in the `type` of its `trigger`, such as `{"type": "fighting.charge", "seconds": 0.8}`, and the map asks the trigger in each update while the action reads. The C++ layer calls it through `input::TriggersClient` and implements it through `input::TriggersProvider`.

In Lua: A trigger runs for each action that names it in every update of every action map, so it stays native, and scripts read the presses of their actions.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `add(name: string, trigger: object<Trigger>, owner: owner)` | `handle<Trigger>` | `frame` | `invalid`, `stale` | Adds a trigger under a name of the id of its plugin and a word, such as `fighting.charge`, under an owner whose end removes it. Fails with `invalid` for a name without the id of a plugin in front and for a name that another trigger takes. |
| `remove(trigger: handle<Trigger>)` | Nothing | `frame` | `stale` | Removes a trigger. An action that names it fails at its next update with a sentence that names the trigger. |

### `haylen.input.ActionSources`

A registry service. The sources of actions that plugins add, which stand in for the bindings of an action to the controls of some layouts of devices, such as the action set of an XR runtime, whose screens let a person move an action to another button. While a source is there, every action map reads the action from it in place of those bindings, and its other bindings, such as keys, still read. The first source of an action answers while several are there. The C++ layer calls it through `input::ActionSourcesClient` and implements it through `input::ActionSourcesProvider`.

In Lua: Scripts set the values of their actions through the virtual input of `haylen.input`, and a source serves the bindings of a system before any script reads them.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `add(description: struct<Description>, source: object<ActionSource>, owner: owner)` | `handle<ActionSource>` | `frame` | `invalid`, `stale`, `unsupported` | Adds a source of an action under an owner, whose end removes it. Fails with `invalid` for an empty name of an action or a source without layouts. |
| `remove(source: handle<ActionSource>)` | Nothing | `frame` | `stale` | Removes a source, whose action reads its bindings again from the next update on. |

#### The struct `ActionSources.Description` of input

What a source stands in for.

| Field | Type | Description |
| --- | --- | --- |
| `action` | `string` | The name of the action. |
| `layouts` | `list<string>` | The layouts of the devices whose bindings the source stands in for, such as `xrController`. |

### `haylen.input.Recognizers`

A registry service. The recognizers of gestures that plugins add, which run in each frame after the recognizer of the taps, double taps, long presses, swipes and pinches of the engine, and whose gestures the app reads in that frame next to those of the engine. Each recognizer names the types of the gestures that it emits, which no other recognizer names. The C++ layer calls it through `input::RecognizersClient` and implements it through `input::RecognizersProvider`.

In Lua: the module `haylen.input` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `add(recognizer: object<Recognizer>, types: list<string>, owner: owner)` | `handle<Recognizer>` | `frame` | `invalid`, `stale` | Adds a recognizer under an owner, whose end removes it, after the recognizers that are already there. It runs from the next frame on. |
| `remove(recognizer: handle<Recognizer>)` | Nothing | `frame` | `stale` | Removes a recognizer, which runs no more from the next frame on. |
| `emit(recognizer: handle<Recognizer>, gesture: struct<Gesture>)` | Nothing | `frame` | `invalid`, `stale`, `unsupported` | Adds a gesture to the gestures of the frame that the recognizers update now, or of the next frame outside of an update, such as for a gesture that a native view of the plugin recognized. |

#### The struct `Recognizers.Gesture` of input

A recognized gesture.

| Field | Type | Description |
| --- | --- | --- |
| `type` | `string` | The type of the gesture, a word in camel case that its recognizer names, such as `circle`. |
| `position` | `vec2` | Where the gesture happened, in the units of the design of the app. |
| `delta` | `vec2` | How far the gesture moved, in the units of the design of the app, or 0. |
| `scale` | `f32` | How much the gesture scales, or 1. |
| `rotation` | `f32` | How much the gesture turns in radians, or 0. |

### `haylen.input.GamepadMappings`

A singleton service. The mappings that tell how gamepads label their face buttons from the USB ids of their maker and product, which plugins and the app add for gamepads whose system reports no layout of their buttons or reports a wrong one, such as a controller of a small maker. A gamepad that a mapping names takes its labels from the mapping added last that names it, before the labels that its system reports. A system that reports no USB ids of its gamepads, such as the GameController framework of Apple platforms, keeps its own labels. The C++ layer calls it through `input::GamepadMappingsClient` and implements it through `input::GamepadMappingsProvider`.

In Lua: the module `haylen.input` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `add(mapping: struct<Mapping>, owner: owner)` | `u32` | `frame` | `invalid`, `stale`, `unsupported` | Adds a mapping under an owner, whose end removes it, before the mappings that are already there. Fails with `invalid` for a vendor or a product outside its range. |
| `remove(mapping: u32)` | Nothing | `frame` | None | Removes a mapping. A mapping that is gone already changes nothing. |

#### The struct `GamepadMappings.Mapping` of input

How the gamepads of a maker, or of one product of it, label their face buttons.

| Field | Type | Description |
| --- | --- | --- |
| `vendor` | `u32` | The USB vendor id of the maker, such as 0x054C, from 1 to 0xFFFF. |
| `product` | `u32` | The USB product id of the gamepad, at most 0xFFFF, or 0 for every gamepad of the maker. |
| `labels` | `enum<platform.Gamepads.Labels>` | How the gamepads label their face buttons. |

### `haylen.input.GlyphSets`

A registry service. The sets of glyphs that plugins and the app add. A prompt asks the sets for the glyph of a control from the set added last to the first, and the first set that has one answers. The C++ layer calls it through `input::GlyphSetsClient` and implements it through `input::GlyphSetsProvider`.

In Lua: the module `haylen.input` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `add(set: object<GlyphSet>, owner: owner)` | `handle<GlyphSet>` | `frame` | `stale` | Adds a set of glyphs under an owner, whose end removes it, before the sets that are already there. |
| `remove(set: handle<GlyphSet>)` | Nothing | `frame` | `stale` | Removes a set of glyphs. |

### `haylen.input.VirtualGamepads`

A registry service. The virtual gamepads that plugins and the app add, which the app reads as any gamepad of `haylen.input`, such as the controller of a remote control over the network or of a tutorial that plays by itself. Each one takes the first gamepad that no gamepad of the platform and no other virtual gamepad holds, from the next stage `haylen.stage.input` on, and keeps it while it stays, and its plugin writes its buttons and axes from any thread. The C++ layer calls it through `input::VirtualGamepadsClient` and implements it through `input::VirtualGamepadsProvider`.

In Lua: the module `haylen.input` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `add(gamepad: object<VirtualGamepad>, description: struct<Description>, owner: owner)` | `handle<VirtualGamepad>` | `frame` | `invalid`, `stale`, `unsupported` | Adds a virtual gamepad under an owner, whose end removes it, and the app reads it from the next stage `haylen.stage.input` on with every button up and every axis at 0. |
| `remove(gamepad: handle<VirtualGamepad>)` | Nothing | `frame` | `stale` | Removes a virtual gamepad, which the app reads as a gamepad that left from the next stage `haylen.stage.input` on. |
| `write(gamepad: handle<VirtualGamepad>, state: struct<State>)` | Nothing | `any` | `invalid`, `stale`, `unsupported` | Writes the buttons and axes of a virtual gamepad, which the app reads from the next stage `haylen.stage.input` on. |
| `getGamepad(gamepad: handle<VirtualGamepad>)` | `u32` | `frame` | `stale` | Returns the gamepad of `haylen.input` that a virtual gamepad is. |

#### The struct `VirtualGamepads.Description` of input

What a virtual gamepad is.

| Field | Type | Description |
| --- | --- | --- |
| `name` | `string` | The name of the gamepad that people read, which the app reads as the name of the gamepad. |
| `labels` | `enum<GamepadLabels>` | How the gamepad labels its face buttons. |

#### The struct `VirtualGamepads.State` of input

The buttons and axes of a virtual gamepad.

| Field | Type | Description |
| --- | --- | --- |
| `buttons` | `list<bool>` | Whether each button is down, in the order of the buttons of `haylen.input`: south, east, west, north, the shoulders, back, start, guide, the sticks and the four directions of the pad, and the buttons past the end of the list are up. |
| `axes` | `list<f32>` | Each axis in the order of `haylen.input`: the left and right sticks from -1 to 1, then the left and right triggers from 0 to 1, and the axes past the end of the list are at 0. |

## The context io

The files of the package of the app, which plugins read in ranges, so a file of any size streams in bounded memory, the packages that plugins mount over it and the file systems that plugins mount by scheme.

### `haylen.io.Package`

An interface. The files of a package, such as a package that a plugin mounts over the package of the app, which every thread lists and opens by their paths relative to the root of the package, with forward slashes, or the files of a file system that a plugin mounts by scheme, which every thread opens by their addresses, such as `content://media/external/images/12`. The engine lets the package go once with `release`, and no call reaches it after that. The C++ layer calls it through `io::PackageClient` and implements it through `io::PackageProvider`.

In Lua: A package lists and opens its files from any thread, where Lua never runs.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `list(directory: string, files: sink<File>)` | Nothing | `any` | `failed` | Writes every file under a folder, at any depth, in the order of their paths, or none for a folder that the package does not hold. |
| `exists(path: string)` | `bool` | `any` | `failed` | Answers whether the package holds a file at the path. |
| `getSize(path: string)` | `u64` | `any` | `failed`, `waiting` | Answers the size of a file. A file system that cannot wait for the answer of its source, such as a server seen from a page, fails with `waiting` until the answer arrived. |
| `open(path: string)` | `object<PackageReader>` | `any` | `failed`, `waiting` | Opens a file for reads in ranges, so a file of any size streams in bounded memory. A file system that cannot wait for the answer of its source, such as a server seen from a page, fails with `waiting` until the answer arrived, and the caller opens the file again in a later frame. |
| `release()` | Nothing | `any` | None | Lets the package go once its mount ended and no read reaches it anymore. The readers that it opened stay valid until each one is released. |

#### The struct `Package.File` of io

A file of a package that a listing writes.

| Field | Type | Description |
| --- | --- | --- |
| `path` | `string` | The path of the file, relative to the root of the package. |

### `haylen.io.PackageReader`

An interface. A file of the package, opened for reads in ranges from any thread, such as the video file that a decoder of the platform reads. The one who receives a reader lets it go once with `release`, and no call reaches it after that. The C++ layer calls it through `io::PackageReaderClient` and implements it through `io::PackageReaderProvider`.

In Lua: A reader of a file reads its ranges from any thread, where Lua never runs, and scripts read whole files through `haylen.assets`.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `getSize()` | `u64` | `any` | None | Answers the size of the file. |
| `read(offset: u64, target: view)` | `u64` | `any` | `invalid`, `failed`, `waiting` | Reads the bytes of the file at an offset into the memory of a data view, as many as the view holds, and fewer only at the end of the file. A reader that cannot wait for its bytes, such as a file of the network on a page, fails with `waiting` for bytes that have not arrived, and the caller reads again once `isWaiting` answers false for the offset. |
| `isWaiting(offset: u64)` | `bool` | `any` | None | Answers whether some of the 64 KiB after an offset, up to the end of the file, have not arrived yet, such as the bytes of a file of the network, and starts bringing them, so a reader that must never wait, such as the decoder of a voice, reads at most that much at once and only once it is there. A file whose bytes are always there answers false. |
| `release()` | Nothing | `any` | None | Lets the reader go, which closes the file once nothing else reads it. |

### `haylen.io.Mounts`

A registry service. The packages that plugins mount over the package of the app, such as a mod or the content that a user made, whose files cover the files of the same paths in the package of the app and in the packages mounted before them. A mount covers the files that the app reads after it, so an asset that already loaded keeps what it read. The C++ layer calls it through `io::MountsClient` and implements it through `io::MountsProvider`.

In Lua: A mounted package lists and opens its files from any thread, where Lua never runs, and scripts read the files of every mount through `haylen.assets` as files of the package.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `add(name: string, package: object<Package>, owner: owner)` | `handle<Package>` | `frame` | `invalid`, `stale` | Mounts a package over the package of the app and the packages mounted before it, under an owner whose end removes the mount. |
| `remove(mount: handle<Package>)` | Nothing | `frame` | `stale` | Removes a mount, so the files of its package no longer cover others. |

### `haylen.io.FileSystems`

A registry service. The file systems that plugins mount by scheme, each of which reads the files of the addresses of its scheme, such as a file that the person picked on Android by its `content://` address, a file of Apple platforms that a security-scoped URL opens or a file handle of the browser. An asset and every read of the files of the app take such an address in place of a path, and the engine hands the address to the file system as it is, which streams its bytes without a copy of the whole file. The C++ layer calls it through `io::FileSystemsClient` and implements it through `io::FileSystemsProvider`.

In Lua: A file system reads the files of its scheme from any thread, where Lua never runs, and scripts load those files by their addresses through `haylen.assets`.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `add(scheme: string, fileSystem: object<Package>, owner: owner)` | `handle<Package>` | `frame` | `invalid`, `stale` | Mounts a file system for the addresses of a scheme that no other file system reads, under an owner whose end removes it. |
| `remove(fileSystem: handle<Package>)` | Nothing | `frame` | `stale` | Removes a file system, so no file system reads the addresses of its scheme. |

## The context localization

The translated text of the app, which the built-in plugin `haylen.localization` provides: the catalog of the languages that the package and the app add, whose current language follows the languages of the system until the app picks one, and the sources of catalogs that plugins add, such as a service that updates the texts of the app without a release, the plural rules that plugins add for languages, and the formatter of numbers, dates and lists that each platform provides from its system.

### `haylen.localization.CatalogSource`

An interface. A source of texts that a plugin adds to the catalog, such as one that downloads the texts of each language from a server. The texts of a source lie over the texts of the package, key by key, and the texts of a source added later lie over those of a source added before it. The C++ layer calls it through `localization::CatalogSourceClient` and implements it through `localization::CatalogSourceProvider`.

In Lua: the module `haylen.plugins` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `load(language: string)` | Nothing | `frame` | `failed` | Asks the source for the texts of a language, once a language becomes the current or the fallback language for the first time since the source was added. The source answers with `CatalogSources.deliver`, at once or later, and delivers again whenever its texts change. |

### `haylen.localization.PluralRule`

An interface. The plural rules of a language that a plugin or a script adds, which pick the plural category of a count, such as the rules of a language that the engine has no rules for or of a language that a game invents for its world. The catalog asks the rules for every text of a plural form in their language. The C++ layer calls it through `localization::PluralRuleClient` and implements it through `localization::PluralRuleProvider`.

In Lua: the module `haylen.localization` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `select(count: f64)` | `enum<Category>` | `frame` | `failed` | Picks the plural category of a count of things, as in `3 apples`. |
| `selectOrdinal(count: f64)` | `enum<Category>` | `frame` | `failed` | Picks the plural category of a rank, as in `3rd`, which is `other` for every rank of a language without ordinal forms. |

#### The enum `PluralRule.Category` of localization

A plural category of the Unicode plural rules, which names a form of a text.

| Value | Description |
| --- | --- |
| `zero` | The form of no things, in the languages whose rules give 0 a form of its own. |
| `one` | The form of one thing, and of the counts that the language says as one. |
| `two` | The form of two things, in the languages with a dual. |
| `few` | The form of a few things, such as 2 to 4 in Czech. |
| `many` | The form of many things, such as 5 and more in Russian. |
| `other` | The form of every other count, which every language has. |

### `haylen.localization.Catalogs`

A singleton service. The catalog of one engine, whose texts the interface of the app and the scripts read in the current language. Keys missing from the current language come from the fallback language, and keys missing from both come back unchanged so the gap shows on screen. The C++ layer calls it through `localization::CatalogsClient` and implements it through `localization::CatalogsProvider`.

In Lua: the module `haylen.localization` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `getLanguage()` | `string` | `frame` | None | Returns the current language, which is empty until a language is added. |
| `getFallback()` | `string` | `frame` | None | Returns the fallback language, whose texts fill the keys that the current language lacks. |
| `setLanguage(language: string)` | Nothing | `frame` | `invalid` | Picks the language of the app, which stays picked while languages are added, so the current language is the added one closest to it, or the fallback language when none is close. |
| `followSystem()` | Nothing | `frame` | None | Lets the current language follow the languages that the person prefers on the system again. |
| `isFollowingSystem()` | `bool` | `frame` | None | Returns whether the current language follows the languages of the system, which it does until the app picks one. |
| `setFallback(language: string)` | Nothing | `frame` | `invalid` | Picks the fallback language, whose texts fill the keys that the current language lacks, among the added languages. |
| `add(language: string, texts: variant)` | Nothing | `frame` | `invalid` | Adds the texts of a language or merges them into the texts it has. Nested maps become dotted keys, a map whose keys are only plural categories, always with `other`, is a plural form, and the entry `@direction` declares the direction of the language, `leftToRight` or `rightToLeft`. The first language added is the fallback language until the app picks another. |
| `getLanguageCount()` | `u32` | `frame` | None | Counts the added languages. |
| `getLanguageAt(index: u32)` | `string` | `frame` | `invalid` | Returns an added language by its place in the order the languages were first added. |
| `findBestMatch(tag: string)` | `string` | `frame` | `invalid` | Returns the added language closest to a language tag: the tag itself, then the tag without its last subtag, again and again, then the first added language of the same language whose script agrees. |
| `isRightToLeft(language: string)` | `bool` | `frame` | `invalid` | Returns whether an added language writes from right to left, as its texts declare. |
| `selectPlural(language: string, count: f64)` | `enum<PluralRule.Category>` | `frame` | `invalid`, `failed` | Returns the plural category of a count of things in a language, by the plural rules that plugins added for the language or a language above it, such as `pt` for `pt-BR`, and by the rules of the engine otherwise, as the plural forms of the texts pick it. |
| `selectOrdinal(language: string, count: f64)` | `enum<PluralRule.Category>` | `frame` | `invalid`, `failed` | Returns the plural category of a rank in a language, as `selectPlural` does for a count. |
| `setPseudo(value: bool)` | Nothing | `frame` | None | Turns every text into a pseudo translation while it is on: accented letters, a third longer and between guillemets, with the placeholders and the tags of rich text kept, so text that overflows its space, that a font cannot draw or that skipped the catalog shows without translating the app. |
| `isPseudo()` | `bool` | `frame` | None | Returns whether the texts show as a pseudo translation. |
| `getRevision()` | `u64` | `frame` | None | Returns a number that grows whenever a text that `getText` answers may change: the language, the fallback, the pseudo translation or the texts of a language changed. The interface of the app keeps each text it translated until the number grows. |
| `has(key: string)` | `bool` | `frame` | None | Returns whether the current or the fallback language holds a text for the key. |
| `getText(key: string, arguments: variant)` | `string` | `frame` | `invalid`, `failed` | Returns the text of the key in the current language with its placeholders filled: `{name}` takes the argument of the name, a `count` argument picks the plural form and `{{` and `}}` give single braces. The text stays valid until the next call of the service. Fails with `failed` when the plural rules that a plugin added fail. |

#### The event `Catalogs.LanguageChanged` of localization

The current language changed, because the app picked one, the languages of the system changed, the fallback changed or the app added a language that matches better. It arrives at the start of the frame after the change.

| Field | Type | Description |
| --- | --- | --- |
| `language` | `string` | The current language. |
| `previous` | `string` | The language that was current before, which is empty when no language was current. |

### `haylen.localization.CatalogSources`

A registry service. The sources of texts that plugins add to the catalog, whose texts lie over the texts of the package while their owners last. The C++ layer calls it through `localization::CatalogSourcesClient` and implements it through `localization::CatalogSourcesProvider`.

In Lua: the module `haylen.plugins` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `add(name: string, source: object<CatalogSource>, owner: owner)` | `handle<CatalogSource>` | `frame` | `invalid`, `stale` | Adds a source under an owner, whose end removes the source with its texts. The engine asks the source for the current and the fallback language at once. |
| `remove(source: handle<CatalogSource>)` | Nothing | `frame` | `stale` | Removes a source with its texts, so the texts under them show again. |
| `deliver(source: handle<CatalogSource>, language: string, texts: string)` | Nothing | `frame` | `invalid`, `stale` | Hands the catalog the texts of a language from a source, which replace what the source delivered for that language before. The texts are read as a language file of the package is read, and they show from the next frame when the language is the current or the fallback language, while the texts of any other language wait until it becomes one. |

### `haylen.localization.PluralRules`

A registry service. The plural rules that plugins and scripts add for languages, which pick the plural forms of the texts of the catalog in place of the rules of the engine. Rules added for a language serve it and every language under it that has none of its own, so rules of `pt` serve `pt-BR`, and the rules added last answer first. The C++ layer calls it through `localization::PluralRulesClient` and implements it through `localization::PluralRulesProvider`.

In Lua: the module `haylen.localization` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `add(language: string, rule: object<PluralRule>, owner: owner)` | `handle<PluralRule>` | `frame` | `invalid`, `stale` | Adds the plural rules of a language under an owner, whose end removes them. The texts of the catalog take the rules from the next frame. |
| `remove(rule: handle<PluralRule>)` | Nothing | `frame` | `stale` | Removes plural rules, so the rules under them pick the forms again. |

### `haylen.localization.Formatter`

A singleton service. The formatter of numbers, dates and lists in a language, with the names and the facts of its calendar, which the runtime of each platform provides from the formatters of its system, so every language that the system knows is written as the system writes it. A plugin of the engine that provides the service replaces the formatter of the platform for that engine. A language that the formatter does not know takes the forms of its base language, or of the root language of the formatter. The C++ layer calls it through `localization::FormatterClient` and implements it through `localization::FormatterProvider`.

Without a provider: This platform has no formatter of numbers, dates and lists, so the app adds a plugin that provides one.

In Lua: the module `haylen.localization` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `formatNumber(language: string, value: f64, options: struct<NumberOptions>)` | `string` | `frame` | `invalid`, `unsupported` | Writes a number in a language. The text stays valid until the next call of the service. |
| `formatDate(language: string, seconds: i64, options: struct<DateOptions>)` | `string` | `frame` | `invalid`, `unsupported` | Writes a moment in a language as a date, a time or both, in the Gregorian calendar. The text stays valid until the next call of the service. |
| `formatList(language: string, items: list<string>, type: enum<ListType>)` | `string` | `frame` | `unsupported` | Joins texts into a list in a language. The text stays valid until the next call of the service. |
| `getCalendar(language: string)` | `struct<Calendar>` | `frame` | `unsupported` | Returns the facts of the Gregorian calendar of a language, which date and time pickers lay out by. |
| `getMonthName(language: string, month: i32, width: enum<Width>)` | `string` | `frame` | `invalid`, `unsupported` | Returns the name of a month as a language writes it alone, such as in the title of a calendar. The text stays valid until the next call of the service. |
| `getDayName(language: string, day: enum<Weekday>, width: enum<Width>)` | `string` | `frame` | `unsupported` | Returns the name of a day of the week as a language writes it alone, such as in the header of a column of a calendar. The text stays valid until the next call of the service. |
| `getDayPeriodName(language: string, period: enum<DayPeriod>)` | `string` | `frame` | `unsupported` | Returns the name of a half of the day that a clock of twelve hours shows next to the hour. The text stays valid until the next call of the service. |

#### The enum `Formatter.NumberStyle` of localization

How a number is written.

| Value | Description |
| --- | --- |
| `decimal` | A plain number with the decimal mark and the grouping of the language. |
| `percent` | A ratio written as a percentage, so 0.25 is 25 percent. |
| `currency` | An amount of the currency of `currency`, with its symbol where the language writes one. |
| `compact` | A short number in the scales of the language, such as `1.2K` or `1,2 Mio.`. |

#### The enum `Formatter.DateParts` of localization

Which parts of a moment are written.

| Value | Description |
| --- | --- |
| `date` | The date alone. |
| `time` | The hour and minute alone, in the clock of the language. |
| `dateAndTime` | The date followed by the hour and minute, joined as the language joins them. |

#### The enum `Formatter.DateStyle` of localization

How a date is written.

| Value | Description |
| --- | --- |
| `short` | The date in numbers, such as `6/21/26`. |
| `medium` | The date with the short name of its month, such as `Jun 21, 2026`. |
| `long` | The date with the full name of its month, such as `June 21, 2026`. |
| `full` | The date with the name of its day, such as `Sunday, June 21, 2026`. |

#### The enum `Formatter.TimeZone` of localization

The time zone that a moment is written in.

| Value | Description |
| --- | --- |
| `device` | The time zone of the device. |
| `offset` | A fixed offset from UTC, which `offsetMinutes` gives. |

#### The enum `Formatter.ListType` of localization

How the items of a list join.

| Value | Description |
| --- | --- |
| `and` | All of the items, such as `red, green, and blue`. |
| `or` | One of the items, such as `red, green, or blue`. |

#### The enum `Formatter.Weekday` of localization

A day of the week.

| Value | Description |
| --- | --- |
| `sunday` | Sunday. |
| `monday` | Monday. |
| `tuesday` | Tuesday. |
| `wednesday` | Wednesday. |
| `thursday` | Thursday. |
| `friday` | Friday. |
| `saturday` | Saturday. |

#### The enum `Formatter.Width` of localization

How long a name is.

| Value | Description |
| --- | --- |
| `short` | The short name that the headers of a calendar show, such as `Mon` or `Jan`. |
| `long` | The full name, such as `Monday` or `January`. |

#### The enum `Formatter.HourCycle` of localization

How the clock of a language counts the hours.

| Value | Description |
| --- | --- |
| `h12` | Twelve hours with a period before and after noon. |
| `h23` | Twenty-four hours from midnight. |

#### The enum `Formatter.DayPeriod` of localization

A half of the day on a clock of twelve hours.

| Value | Description |
| --- | --- |
| `am` | The period before noon. |
| `pm` | The period from noon. |

#### The struct `Formatter.NumberOptions` of localization

How `formatNumber` writes a number.

| Field | Type | Description |
| --- | --- | --- |
| `style` | `enum<NumberStyle>` | The style of the number. |
| `minimumFractionDigits` | `i32` | The fewest digits after the decimal mark, from 0 to 20, or -1 for the default of the style. |
| `maximumFractionDigits` | `i32` | The most digits after the decimal mark, from 0 to 20 and not below the minimum, or -1 for the default of the style: 3 for decimals, 0 for percentages, the digits of the currency for amounts and the digits that the language shows for compact numbers. |
| `currency` | `string` | The ISO 4217 code of the currency of an amount, such as `EUR`. |
| `grouping` | `bool` | Whether the digits of large numbers are grouped, such as `1,000`. |

#### The struct `Formatter.DateOptions` of localization

How `formatDate` writes a moment.

| Field | Type | Description |
| --- | --- | --- |
| `parts` | `enum<DateParts>` | Which parts of the moment are written. |
| `date` | `enum<DateStyle>` | The style of the date, where the parts hold one. |
| `timeZone` | `enum<TimeZone>` | The time zone of the moment. |
| `offsetMinutes` | `i32` | The offset from UTC in minutes of the `offset` time zone, from -1080 to 1080. |

#### The struct `Formatter.Calendar` of localization

The facts of the Gregorian calendar of a language.

| Field | Type | Description |
| --- | --- | --- |
| `firstDay` | `enum<Weekday>` | The day that starts the weeks. |
| `hourCycle` | `enum<HourCycle>` | How the clock counts the hours. |

## The context lua

The Lua layer, which the plugin `haylen.lua` provides in an app that runs Lua: the modules that scripts require, from the Lua source of a plugin or from objects of registered types, and the services that plugins publish for scripts, which every Lua module of the engine and of plugins reaches through the same registries.

The Lua modules that bind the context through its clients, whose names follow the verbs of the Lua API: `haylen.plugins`.

### `haylen.lua.Module`

An interface. A Lua module of a plugin, which the Lua layer builds the first time a script requires it. The C++ layer calls it through `lua::ModuleClient` and implements it through `lua::ModuleProvider`.

In Lua: Scripts load each module of the registry by its name with `require`, so no module of the engine binds the registry itself.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `getSource()` | `string` | `frame` | None | Returns the Lua source of the module, which returns the value of the module as a file of `source/` does, or an empty text for a module of objects. |
| `getFieldCount()` | `u32` | `frame` | None | Returns the number of the objects of a module of objects. |
| `getField(index: u32)` | `struct<Field>` | `frame` | `invalid` | Returns an object of a module of objects by its place. |

#### The struct `Module.Field` of lua

A named object of a module of objects.

| Field | Type | Description |
| --- | --- | --- |
| `name` | `string` | The name of the field of the module, in `camelCase`. |
| `object` | `instance` | The object, of a registered type whose accessors tell when it stops being usable. |

### `haylen.lua.Service`

An interface. A service that a plugin publishes for scripts. The C++ layer calls it through `lua::ServiceClient` and implements it through `lua::ServiceProvider`.

In Lua: the module `haylen.plugins` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `getInstance()` | `instance` | `frame` | None | Returns the object that scripts reach, of a registered type whose accessors tell when it stops being usable. |

### `haylen.lua.Searcher`

An interface. A searcher of Lua modules of a plugin, which the Lua layer asks for a name that no other module takes. The C++ layer calls it through `lua::SearcherClient` and implements it through `lua::SearcherProvider`.

In Lua: Scripts load the modules that the searchers find with `require`, so no module of the engine binds the registry itself.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `find(name: string)` | `string` | `frame` | None | Returns the Lua source of the module of a name, which returns the value of the module as a file of `source/` does, or an empty text when the searcher has no module of the name. |

### `haylen.lua.Autoload`

An interface. An autoload of a plugin. The C++ layer calls it through `lua::AutoloadClient` and implements it through `lua::AutoloadProvider`.

In Lua: Scripts add autoloads with `haylen.autoload`, which the module `haylen` binds.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `getModule()` | `string` | `frame` | None | Returns the name of the Lua module of the autoload, which `require` loads and which returns the table of the autoload, such as `analytics` of a plugin. |

### `haylen.lua.Modules`

A registry service. The Lua modules that scripts require by name besides the modules of the engine, such as `maps` of a plugin: a module of Lua source runs the first time a script requires it, and a module of objects is a table of named objects of registered types, whose properties and methods scripts reach with no binding of their own. The C++ layer calls it through `lua::ModulesClient` and implements it through `lua::ModulesProvider`.

In Lua: Scripts load each module of the registry by its name with `require`, so no module of the engine binds the registry itself.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `add(name: string, module: object<Module>, owner: owner)` | `handle<Module>` | `frame` | `invalid`, `stale` | Adds a module under its name, which `require` takes, under an owner whose end removes it, so a later `require` of the name fails while a script keeps what it already required. |
| `replace(name: string, module: object<Module>, owner: owner)` | `handle<Module>` | `frame` | `invalid`, `stale` | Adds a module that takes the place of the module of the engine of the same name, such as `haylen.ui`, under an owner whose end brings the module of the engine back. A script that required the module of the engine before keeps it, and the next `require` gets the module of the plugin. |
| `remove(module: handle<Module>)` | Nothing | `frame` | `stale` | Removes a module. |

### `haylen.lua.Services`

A registry service. The services that plugins publish for scripts by name, which `haylen.plugins.service` returns: an object of a registered type that a native plugin publishes, or the table that a Lua plugin provides. A name that several plugins publish answers with the one published last, so a plugin replaces what scripts reach under a name. The C++ layer calls it through `lua::ServicesClient` and implements it through `lua::ServicesProvider`.

In Lua: the module `haylen.plugins` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `add(name: string, service: object<Service>, owner: owner)` | `handle<Service>` | `frame` | `invalid`, `stale` | Publishes a service for scripts under a name, under an owner whose end removes it. |
| `remove(service: handle<Service>)` | Nothing | `frame` | `stale` | Removes a service, so its name answers with the one published before it, if any. |

### `haylen.lua.Searchers`

A registry service. The searchers that find the Lua modules that scripts require by a name that no module of the engine, of the package or of `haylen.lua.Modules` takes, such as the modules of a plugin that keeps its scripts in a store of its own. The Lua layer asks the searchers in the order they were added after the modules of the package, and the first that knows the name gives the source of the module. The C++ layer calls it through `lua::SearchersClient` and implements it through `lua::SearchersProvider`.

In Lua: Scripts load the modules that the searchers find with `require`, so no module of the engine binds the registry itself.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `add(searcher: object<Searcher>, owner: owner)` | `handle<Searcher>` | `frame` | `stale` | Adds a searcher after the searchers added before it, under an owner whose end removes it. |
| `remove(searcher: handle<Searcher>)` | Nothing | `frame` | `stale` | Removes a searcher, so `require` no longer asks it. |

### `haylen.lua.Autoloads`

A registry service. The autoloads that plugins add to an app that runs Lua, app-wide modules that live as long as the app and receive its lifecycle callbacks, as the autoloads of `lua.autoloads` of `haylen.json` do. An autoload that a plugin adds before the app starts loads before the autoloads of the app, and one that it adds while the app runs loads at once. Each autoload takes the name that `haylen.autoload` gives its module, such as `playerData` for `state.player-data`. The C++ layer calls it through `lua::AutoloadsClient` and implements it through `lua::AutoloadsProvider`.

In Lua: Scripts add autoloads with `haylen.autoload`, which the module `haylen` binds.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `add(autoload: object<Autoload>, owner: owner)` | `handle<Autoload>` | `frame` | `invalid`, `stale` | Adds an autoload under an owner whose end stops it, calling the `stop` of its table, and takes it out of `haylen.autoloads`. |
| `remove(autoload: handle<Autoload>)` | Nothing | `frame` | `stale` | Stops an autoload and takes it out of `haylen.autoloads`. |

## The context navigation2d

The 2D navigation of the engine, which the built-in plugin `haylen.navigation2d` provides: the backends that bake the navigation meshes of an app from geometry and read their files, which plugins add and the app chooses by name, the part of each mesh that answers its queries, carves its obstacles and rebuilds its tiles, and the part of each crowd that moves its agents over a mesh.

The Lua modules that bind the context through its clients, whose names follow the verbs of the Lua API: `haylen.navigation2d`.

#### The enum `LinkKind2D` of navigation2d

How an agent crosses a link.

| Value | Description |
| --- | --- |
| `jump` | Through the air from its start to its end. |
| `ladder` | Climbing from its start to its end. |
| `teleport` | At once from its start to its end. |

#### The struct `AreaCosts2D` of navigation2d

The cost of walking each of the 64 areas of a mesh and the areas that a search never enters.

| Field | Type | Description |
| --- | --- | --- |
| `costs` | `list<f32>` | The 64 costs, one for each area, which multiply the length of a step through it. |
| `excludedAreas` | `u64` | The areas that a search never enters, one bit for each area. |

#### The struct `Link2D` of navigation2d

A link between two points of a mesh that an agent crosses by its kind, such as a jump over a river.

| Field | Type | Description |
| --- | --- | --- |
| `start` | `vec2` | Where the link starts, in the units of the world. |
| `end` | `vec2` | Where the link ends, in the units of the world. |
| `radius` | `f32` | How far from its ends the link reaches the triangles of the mesh, in the units of the world. |
| `bidirectional` | `bool` | Whether agents cross the link in both directions. |
| `kind` | `enum<LinkKind2D>` | How an agent crosses the link. |
| `area` | `string` | The name of the area of the link. |

#### The struct `Geometry2D` of navigation2d

The geometry that a mesh bakes from, which the engine checked: polygons with the area that each paints, in the order they paint, and the links.

| Field | Type | Description |
| --- | --- | --- |
| `areas` | `list<string>` | The names of the areas from area 1 on, `ground` first, while area 0 is `none`, which cuts holes. |
| `points` | `list<f32>` | The points of the outlines of the polygons one after the other, two numbers each, in the units of the world. |
| `polygons` | `list<u32>` | The number of points of each polygon, at least 3, in the order of the points. |
| `polygonAreas` | `list<u32>` | The area that each polygon paints. |
| `links` | `list<struct<Link2D>>` | The links. |

#### The struct `BakeSettings2D` of navigation2d

How a mesh bakes, which the engine checked, in the units of the world.

| Field | Type | Description |
| --- | --- | --- |
| `tileSize` | `f32` | The side of a tile. |
| `maxObstacles` | `u32` | The most obstacles at once. |
| `hasBounds` | `bool` | Whether `bounds` limits the mesh, while the bounds of the geometry do otherwise. |
| `bounds` | `rect` | The part of the world that the mesh covers. |

### `haylen.navigation2d.Crowd2D`

An interface. The part of a crowd that the backend of its mesh holds, which moves the agents of the crowd over the mesh. The engine checks every value before it reaches the crowd and calls it on the frame thread, only with agents that the crowd holds and filters that it added, and the crowd keeps what it needs of its mesh alive. A crowd of the engine that a plugin calls checks every value as the crowds of scripts do and fails with `invalid` for one out of its range. The C++ layer calls it through `navigation2d::Crowd2DClient` and implements it through `navigation2d::Crowd2DProvider`.

In Lua: Scripts reach the part of a crowd through the methods of the `Crowd2D` that `haylen.navigation2d` makes, which checks every value before it reaches the backend.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `addFilter(filter: struct<AreaCosts2D>)` | `u32` | `frame` | `invalid`, `unsupported` | Adds a filter after the default filter 0 and returns its index. |
| `setFilter(index: u32, filter: struct<AreaCosts2D>)` | Nothing | `frame` | `invalid`, `unsupported` | Replaces a filter. |
| `addAgent(agent: struct<Agent>)` | `u32` | `frame` | `invalid`, `unsupported` | Adds an agent at the point of the mesh closest to its position to a crowd that has room for it, or leaves it `invalid` when the mesh is not near. |
| `setAgent(agent: u32, values: struct<Agent>)` | Nothing | `frame` | `invalid`, `unsupported` | Gives an agent new values where it is. It keeps its position, its velocity, its target and its path, and the position of the values is not read. |
| `removeAgent(agent: u32)` | `bool` | `frame` | `invalid` | Removes an agent and returns whether the crowd held it. |
| `hasAgent(agent: u32)` | `bool` | `frame` | None | Returns whether the crowd holds an agent. |
| `readAgents(agents: sink<AgentMotion>)` | Nothing | `frame` | None | Writes every agent with its position and velocity into the sink, in an order that changes only when an agent is added or removed. |
| `setTarget(agent: u32, target: vec2)` | `bool` | `frame` | `invalid` | Sends an agent to the point of the mesh near a target and returns whether a triangle is near it. |
| `setVelocity(agent: u32, velocity: vec2)` | Nothing | `frame` | `invalid` | Moves an agent at a velocity instead of toward its target. |
| `clearTarget(agent: u32)` | Nothing | `frame` | `invalid` | Stops an agent. |
| `setPosition(agent: u32, position: vec2)` | `bool` | `frame` | `invalid` | Moves an agent to the point of the mesh closest to a position at once and returns whether a triangle is near it. |
| `completeLink(agent: u32)` | `bool` | `frame` | `invalid` | Lets an agent that waits at the start of a link go on from its end and returns whether it waited there. |
| `step(deltaSeconds: f32)` | Nothing | `frame` | `invalid`, `failed` | Moves every agent over a step of time, through the jobs of `haylen.core.Jobs` where the crowd spreads its work. |
| `getAgent(agent: u32)` | `struct<AgentFacts>` | `frame` | `invalid` | Returns where an agent is and what it does. |
| `readLinkEntries(entries: sink<LinkEntry>)` | Nothing | `frame` | None | Writes the agents that reached a link in the last step into the sink. |
| `drawDebug(target: object<debug.DebugDraw>)` | Nothing | `frame` | None | Draws the agents, their paths and their targets through a debug drawing. |
| `release()` | Nothing | `frame` | None | Lets go of the crowd, which its holder calls once. |

#### The enum `Crowd2D.AgentState` of navigation2d

What an agent of a crowd does.

| Value | Description |
| --- | --- |
| `walking` | It walks on the mesh. |
| `onLink` | It crosses a link. |
| `invalid` | It is not on the mesh. |

#### The enum `Crowd2D.Avoidance` of navigation2d

How carefully an agent picks a velocity that avoids the others.

| Value | Description |
| --- | --- |
| `none` | It walks straight at them. |
| `low` | It avoids a few of the closest ones. |
| `medium` | It avoids more of the closest ones. |
| `high` | It avoids the most of the closest ones. |

#### The enum `Crowd2D.LinkTraversal` of navigation2d

How an agent crosses a link.

| Value | Description |
| --- | --- |
| `automatic` | By the kind of the link, at once for a teleport, at the speed of the agent for a jump and at `climbSpeed` for a ladder. |
| `manual` | It stops at the start of the link until `completeLink`. |

#### The struct `Crowd2D.Options` of navigation2d

The size of a crowd, which the engine checked.

| Field | Type | Description |
| --- | --- | --- |
| `maxAgents` | `u32` | The most agents at once. |
| `maxAgentRadius` | `f32` | The largest radius of an agent, in the units of the world. |
| `pathBudget` | `u32` | The most search steps that the path requests of all agents take in each step. |

#### The struct `Crowd2D.Agent` of navigation2d

An agent that the engine checked, in the units of the world and seconds.

| Field | Type | Description |
| --- | --- | --- |
| `position` | `vec2` | Where the agent starts. |
| `radius` | `f32` | The radius. |
| `maxSpeed` | `f32` | The top speed, in units per second. |
| `maxAcceleration` | `f32` | The acceleration, in units per second squared. |
| `collisionRange` | `f32` | How far the agent looks for walls and agents, which is 12 times the radius for zero. |
| `pathOptimizationRange` | `f32` | How far ahead the agent shortens its path, which is 30 times the radius for zero. |
| `separationWeight` | `f32` | How strongly the agent keeps apart from the others while `separation` is set. |
| `avoidance` | `enum<Avoidance>` | How carefully the agent avoids the others. |
| `anticipateTurns` | `bool` | Whether the agent slows before turns. |
| `optimizeVisibility` | `bool` | Whether the agent skips corners that it sees past. |
| `optimizeTopology` | `bool` | Whether the agent plans its path again from time to time, so it takes a shorter way that opened. |
| `separation` | `bool` | Whether the agent keeps apart from the others. |
| `filter` | `u32` | The filter that `addFilter` added, 0 for the default one. |
| `linkTraversal` | `enum<LinkTraversal>` | How the agent crosses links. |
| `climbSpeed` | `f32` | The speed on a ladder, in units per second. |

#### The struct `Crowd2D.AgentFacts` of navigation2d

Where an agent is and what it does.

| Field | Type | Description |
| --- | --- | --- |
| `position` | `vec2` | The position, in the units of the world. |
| `velocity` | `vec2` | The velocity, in units per second. |
| `state` | `enum<AgentState>` | What the agent does. |
| `partial` | `bool` | Whether the path to the target ends short of it. |
| `hasTarget` | `bool` | Whether the agent has a target. |
| `target` | `vec2` | The target, in the units of the world. |

#### The struct `Crowd2D.AgentMotion` of navigation2d

An agent with its position and velocity.

| Field | Type | Description |
| --- | --- | --- |
| `agent` | `u32` | The agent. |
| `position` | `vec2` | The position, in the units of the world. |
| `velocity` | `vec2` | The velocity, in units per second. |

#### The struct `Crowd2D.LinkEntry` of navigation2d

An agent that reached a link in the last step.

| Field | Type | Description |
| --- | --- | --- |
| `agent` | `u32` | The agent. |
| `link` | `u32` | The link. |
| `kind` | `enum<LinkKind2D>` | How the agent crosses it. |
| `start` | `vec2` | Where the link starts, in the units of the world. |
| `end` | `vec2` | Where the link ends, in the units of the world. |

### `haylen.navigation2d.NavMesh2D`

An interface. The part of a navigation mesh that its backend holds: its triangles, links and obstacles, the queries over them and the rebuilds of its tiles. The engine checks every value before it reaches the mesh and calls it on the frame thread, except `encode`, `getFacts` and `readAreas`, which may run on any thread while nothing changes the mesh. A mesh of the engine that a plugin calls checks every value as the meshes of scripts do and fails with `invalid` for one out of its range. The C++ layer calls it through `navigation2d::NavMesh2DClient` and implements it through `navigation2d::NavMesh2DProvider`.

In Lua: Scripts reach the part of a mesh through the methods of the `NavMesh2D` that `haylen.navigation2d` makes, which checks every value before it reaches the backend.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `encode(pieces: sink<Piece>)` | Nothing | `any` | `failed` | Writes the file of the mesh into the sink, in one piece or more, which `decode` of the backend reads. |
| `getFacts()` | `struct<Facts>` | `any` | None | Returns what the mesh keeps from its bake on. |
| `readAreas(areas: sink<Area>)` | Nothing | `any` | None | Writes the names of the areas of the mesh into the sink from area 1 on. |
| `getCounts()` | `struct<Counts>` | `frame` | None | Returns how much the mesh holds now. |
| `findNearest(point: vec2, query: struct<Query>)` | `struct<Location>` | `frame` | `invalid`, `unsupported` | Returns the point of the mesh closest to a point within the search extents. |
| `findPath(start: vec2, goal: vec2, query: struct<Query>, points: sink<PathPoint>)` | `struct<PathFacts>` | `frame` | `invalid`, `unsupported` | Writes the straight path from the start to the goal that keeps the radius of the query from every wall into the sink, turning only at corners, and returns how it reaches the goal. |
| `raycast(start: vec2, end: vec2, query: struct<Query>)` | `struct<Hit>` | `frame` | `invalid`, `unsupported` | Casts a ray through the triangles from the start toward the end, which hits at the start when the start is not within the search extents. |
| `moveAlongSurface(start: vec2, end: vec2, query: struct<Query>)` | `struct<Location>` | `frame` | `invalid`, `unsupported` | Moves from the start toward the end across the triangles, sliding along the walls that it meets, and returns where it stopped, or no point when the start is off the mesh. |
| `findDistanceToWall(point: vec2, radius: f32, query: struct<Query>)` | `struct<WallHit>` | `frame` | `invalid`, `unsupported` | Returns the closest wall within a radius of a point. |
| `findRandomPoint(seed: u64, query: struct<Query>)` | `struct<Location>` | `frame` | `invalid`, `unsupported` | Returns a point of the mesh where every part of its area is as likely as any other, or no point for a mesh without triangles that the filter passes. |
| `findRandomPointAround(center: vec2, radius: f32, seed: u64, query: struct<Query>)` | `struct<Location>` | `frame` | `invalid`, `unsupported` | Returns a point within a radius of a center that the center reaches, where every part of its area is as likely as any other. |
| `addObstacle(obstacle: struct<Obstacle>)` | `u32` | `frame` | `invalid`, `unsupported` | Adds an obstacle to a mesh that has room for it within the `maxObstacles` of its settings and returns its id, while its tiles rebuild in the next `update`. |
| `setObstacle(id: u32, obstacle: struct<Obstacle>)` | Nothing | `frame` | `invalid`, `unsupported` | Moves or changes an obstacle that the mesh holds. |
| `removeObstacle(id: u32)` | `bool` | `frame` | `invalid` | Removes an obstacle and returns whether the mesh held it. |
| `getObstacle(id: u32)` | `struct<FoundObstacle>` | `frame` | `invalid` | Returns an obstacle. |
| `addLink(link: struct<Link2D>)` | `u32` | `frame` | `invalid`, `unsupported` | Adds a link and returns its id, while the links of the geometry of the bake take the ids from 1 on in their order. |
| `removeLink(id: u32)` | `bool` | `frame` | `invalid` | Removes a link and returns whether the mesh held it. |
| `getLink(id: u32)` | `struct<FoundLink>` | `frame` | `invalid` | Returns a link. |
| `rebuild(geometry: struct<Geometry2D>, area: rect)` | Nothing | `frame` | `invalid`, `unsupported` | Marks the tiles that an area of new geometry reaches, which rebuild in the next `update`. |
| `update()` | Nothing | `frame` | `failed` | Starts the rebuilds of the marked tiles, through the jobs of `haylen.core.Jobs` where the mesh spreads its work, and places the tiles that finished. |
| `whenUpToDate(done: callback<Settled>)` | Nothing | `frame` | None | Calls back on the frame thread once no tile waits to rebuild, at once when none waits, or once a rebuild failed. |
| `readTriangles(triangles: sink<Triangle>)` | Nothing | `frame` | None | Writes the triangles of the mesh into the sink, such as to draw the mesh. |
| `drawDebug(target: object<debug.DebugDraw>)` | Nothing | `frame` | None | Draws the triangles, links and obstacles through a debug drawing. |
| `createCrowd(options: struct<Crowd2D.Options>)` | `object<Crowd2D>` | `frame` | `invalid`, `unsupported` | Makes the part of a crowd that walks the mesh. |
| `release()` | Nothing | `frame` | None | Lets go of the mesh, which its holder calls once, while the crowds of the mesh may stay. |

#### The enum `NavMesh2D.PathStatus` of navigation2d

How a path reaches its goal.

| Value | Description |
| --- | --- |
| `complete` | It ends at the goal. |
| `partial` | It ends at the point closest to the goal that the start reaches. |
| `outside` | It has no points, because the start or the goal is not within the search extents of the mesh or has no room for the radius. |

#### The enum `NavMesh2D.ObstacleShape` of navigation2d

The shape of an obstacle.

| Value | Description |
| --- | --- |
| `circle` | A circle of `radius` around `position`. |
| `box` | A box of `halfExtents` around `position`, turned by `rotation`. |
| `polygon` | A polygon of `points` around `position`, turned by `rotation`. |

#### The struct `NavMesh2D.Query` of navigation2d

How a query searches the mesh, which the engine checked.

| Field | Type | Description |
| --- | --- | --- |
| `filter` | `struct<AreaCosts2D>` | The costs of the areas and the areas that the query never enters. |
| `searchExtents` | `vec2` | How far from a point the query looks for the mesh along each axis, in the units of the world. |
| `maxNodes` | `u32` | The most triangles that a search visits. |
| `maxPolygons` | `u32` | The most triangles that a path keeps. |
| `maxPoints` | `u32` | The most points of a path. |
| `radius` | `f32` | The distance that a path keeps from every wall, in the units of the world. |

#### The struct `NavMesh2D.Location` of navigation2d

A point on the mesh, or no point.

| Field | Type | Description |
| --- | --- | --- |
| `found` | `bool` | Whether the query found a point. |
| `position` | `vec2` | The point, in the units of the world. |
| `polygon` | `u64` | The triangle of the point. |
| `area` | `u32` | The area of the triangle. |

#### The struct `NavMesh2D.PathPoint` of navigation2d

A point of a path.

| Field | Type | Description |
| --- | --- | --- |
| `position` | `vec2` | The point, in the units of the world. |
| `link` | `u32` | The link that starts at the point, or 0. |

#### The struct `NavMesh2D.PathFacts` of navigation2d

How a path reaches its goal.

| Field | Type | Description |
| --- | --- | --- |
| `status` | `enum<PathStatus>` | How the path reaches its goal. |
| `length` | `f32` | The length of the path, in the units of the world. |

#### The struct `NavMesh2D.Hit` of navigation2d

Where a ray along the mesh stopped, or no hit when it reached its end.

| Field | Type | Description |
| --- | --- | --- |
| `hit` | `bool` | Whether the ray stopped before its end. |
| `point` | `vec2` | Where it stopped, in the units of the world. |
| `normal` | `vec2` | The normal of the wall that it hit. |
| `distance` | `f32` | The distance from the start, in the units of the world. |
| `fraction` | `f32` | The share of the way from the start to the end. |
| `polygon` | `u64` | The triangle that the ray stopped in. |

#### The struct `NavMesh2D.WallHit` of navigation2d

The closest wall within a radius of a point, or no wall.

| Field | Type | Description |
| --- | --- | --- |
| `found` | `bool` | Whether a wall is within the radius. |
| `distance` | `f32` | The distance to the wall, in the units of the world. |
| `position` | `vec2` | The closest point of the wall, in the units of the world. |
| `normal` | `vec2` | The direction from the wall toward the point. |

#### The struct `NavMesh2D.Obstacle` of navigation2d

An obstacle that carves the mesh, which the engine checked, in the units of the world and radians.

| Field | Type | Description |
| --- | --- | --- |
| `shape` | `enum<ObstacleShape>` | The shape. |
| `position` | `vec2` | The center of a circle or a box, or the origin of the points of a polygon. |
| `radius` | `f32` | The radius of a circle. |
| `halfExtents` | `vec2` | The half extents of a box. |
| `rotation` | `f32` | The turn of a box or a polygon. |
| `points` | `list<f32>` | The points of a polygon around its position, two numbers each. |

#### The struct `NavMesh2D.FoundObstacle` of navigation2d

An obstacle, or no obstacle.

| Field | Type | Description |
| --- | --- | --- |
| `found` | `bool` | Whether the mesh holds the obstacle. |
| `obstacle` | `struct<Obstacle>` | The obstacle. |

#### The struct `NavMesh2D.FoundLink` of navigation2d

A link, or no link.

| Field | Type | Description |
| --- | --- | --- |
| `found` | `bool` | Whether the mesh holds the link. |
| `link` | `struct<Link2D>` | The link. |

#### The struct `NavMesh2D.Counts` of navigation2d

How much the mesh holds now.

| Field | Type | Description |
| --- | --- | --- |
| `polygons` | `u32` | The triangles. |
| `obstacles` | `u32` | The obstacles. |
| `links` | `u32` | The links. |
| `pendingTiles` | `u32` | The tiles that wait to rebuild. |
| `upToDate` | `bool` | Whether no tile waits to rebuild and every link joined the mesh. |

#### The struct `NavMesh2D.Facts` of navigation2d

What a mesh keeps from its bake on.

| Field | Type | Description |
| --- | --- | --- |
| `settings` | `struct<BakeSettings2D>` | The settings that it baked with. |
| `bounds` | `rect` | The part of the world that it covers. |
| `tiles` | `u32` | The tiles. |

#### The struct `NavMesh2D.Area` of navigation2d

The name of an area.

| Field | Type | Description |
| --- | --- | --- |
| `name` | `string` | The name. |

#### The struct `NavMesh2D.Piece` of navigation2d

A piece of the bytes of a file.

| Field | Type | Description |
| --- | --- | --- |
| `data` | `bytes` | The bytes. |

#### The struct `NavMesh2D.Triangle` of navigation2d

A triangle of a mesh.

| Field | Type | Description |
| --- | --- | --- |
| `a` | `vec2` | The first corner, in the units of the world. |
| `b` | `vec2` | The second corner, in the units of the world. |
| `c` | `vec2` | The third corner, in the units of the world. |
| `area` | `u32` | The area of the triangle. |

#### The struct `NavMesh2D.Settled` of navigation2d

How the rebuilds of a mesh ended.

| Field | Type | Description |
| --- | --- | --- |
| `failure` | `string` | The sentence of the rebuild that failed, or empty when every tile rebuilt. |

### `haylen.navigation2d.Backend2D`

An interface. A backend of 2D navigation by name, such as the built-in `delaunay`, which bakes the navigation meshes of an app from geometry, reads the files that its meshes wrote, and makes the part of each mesh that answers its queries and moves its crowds. The engine checks every value before it reaches the backend. The C++ layer calls it through `navigation2d::Backend2DClient` and implements it through `navigation2d::Backend2DProvider`.

In Lua: Backends bake on the workers of the task pool, where Lua never runs, and scripts bake meshes with `navigation2d.buildNavMesh` and `navigation2d.buildNavMeshAsync`, which take the backend that the key `navigation2d.backend` of `haylen.json` chooses.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `getName()` | `string` | `any` | None | Returns the name that apps choose the backend by, such as `delaunay`. |
| `bake(geometry: struct<Geometry2D>, settings: struct<BakeSettings2D>)` | `object<NavMesh2D>` | `any` | `invalid`, `unsupported` | Bakes a mesh from geometry that holds polygons, on the calling thread, which is a worker of the task pool or the frame thread, failing with `invalid` for geometry that the backend cannot bake. |
| `decode(bytes: bytes, file: string)` | `object<NavMesh2D>` | `any` | `invalid` | Reads the bytes of a file that `encode` of a mesh of this backend wrote, failing with `invalid` and a sentence that names the file for bytes that are damaged or that another backend or version wrote. |

### `haylen.navigation2d.Backends2D`

A registry service. The backends that bake the 2D navigation meshes of an app, by name, with the built-in `delaunay` among them. The key `navigation2d.backend` of `haylen.json` chooses the backend of new meshes, which is the first one added without it, and a mesh that a backend made stays usable after the backend leaves. The C++ layer calls it through `navigation2d::Backends2DClient` and implements it through `navigation2d::Backends2DProvider`.

In Lua: Backends bake on the workers of the task pool, where Lua never runs, and scripts bake meshes with `navigation2d.buildNavMesh` and `navigation2d.buildNavMeshAsync`, which take the backend that the key `navigation2d.backend` of `haylen.json` chooses.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `add(backend: object<Backend2D>, owner: owner)` | `handle<Backend>` | `frame` | `invalid`, `stale` | Adds a backend under the owner, failing with `invalid` for a name that another backend holds. |
| `remove(backend: handle<Backend>)` | Nothing | `frame` | `stale` | Removes a backend. |
| `find(name: string)` | `object<Backend2D>` | `frame` | `notFound` | Returns the backend of a name, such as the built-in `delaunay` that a backend of a plugin wraps, which stays valid while the backend is added. |

## The context navigation3d

The 3D navigation of the engine, which the built-in plugin `haylen.navigation3d` provides: the backends that bake the navigation meshes of an app from geometry and read their files, which plugins add and the app chooses by name, the part of each mesh that answers its queries, carves its obstacles and rebuilds its tiles, and the part of each crowd that moves its agents over a mesh.

The Lua modules that bind the context through its clients, whose names follow the verbs of the Lua API: `haylen.navigation3d`.

#### The enum `LinkKind3D` of navigation3d

How an agent crosses a link.

| Value | Description |
| --- | --- |
| `jump` | On an arc from its start to its end. |
| `ladder` | Climbing from its start to its end. |
| `teleport` | At once from its start to its end. |

#### The enum `Partition3D` of navigation3d

How a bake splits the walkable cells of a tile into regions.

| Value | Description |
| --- | --- |
| `watershed` | Into regions that grow from the middle of open ground, which gives the best polygons and bakes slowest. |
| `monotone` | Into strips, which bakes fastest and gives long thin polygons. |
| `layers` | Into layers that never overlap, which suits tiles with many floors. |

#### The struct `AreaCosts3D` of navigation3d

The cost of walking each of the 64 areas of a mesh and the areas that a search never enters.

| Field | Type | Description |
| --- | --- | --- |
| `costs` | `list<f32>` | The 64 costs, one for each area, which multiply the length of a step through it. |
| `excludedAreas` | `u64` | The areas that a search never enters, one bit for each area. |

#### The struct `Link3D` of navigation3d

A link between two points of a mesh that an agent crosses by its kind, such as a jump over a gap.

| Field | Type | Description |
| --- | --- | --- |
| `start` | `vec3` | Where the link starts, in meters. |
| `end` | `vec3` | Where the link ends, in meters. |
| `radius` | `f32` | How far from its ends the link reaches the polygons of the mesh, in meters. |
| `bidirectional` | `bool` | Whether agents cross the link in both directions. |
| `kind` | `enum<LinkKind3D>` | How an agent crosses the link. |
| `area` | `string` | The name of the area of the link. |

#### The struct `Volume3D` of navigation3d

A volume of the geometry of a bake that marks the walkable cells inside it with an area.

| Field | Type | Description |
| --- | --- | --- |
| `outline` | `list<f32>` | The corners of the outline seen from above, three numbers each, in meters. |
| `bottom` | `f32` | The bottom of the volume, in meters. |
| `top` | `f32` | The top of the volume, in meters. |
| `area` | `u32` | The area that the volume marks. |

#### The struct `Geometry3D` of navigation3d

The geometry that a mesh bakes from, which the engine checked: triangles with the area of each, the volumes that mark areas and the links.

| Field | Type | Description |
| --- | --- | --- |
| `areas` | `list<string>` | The names of the areas from area 1 on, `ground` first, while area 0 is `none`, which is never walked. |
| `vertices` | `list<f32>` | The vertices, three numbers each, in meters. |
| `triangles` | `list<u32>` | The vertices of the triangles, three for each triangle, whose corners run counter-clockwise seen from above. |
| `triangleAreas` | `list<u32>` | The area of each triangle. |
| `volumes` | `list<struct<Volume3D>>` | The volumes. |
| `links` | `list<struct<Link3D>>` | The links. |

#### The struct `BakeSettings3D` of navigation3d

How a mesh bakes, which the engine checked, in meters and radians.

| Field | Type | Description |
| --- | --- | --- |
| `cellSize` | `f32` | The width of a cell of the grid that the geometry turns into. |
| `cellHeight` | `f32` | The height of a cell. |
| `agentHeight` | `f32` | The height that an agent needs above the ground. |
| `agentRadius` | `f32` | The distance that an agent keeps from walls. |
| `agentMaxClimb` | `f32` | The highest step that an agent climbs. |
| `agentMaxSlope` | `f32` | The steepest slope that an agent walks. |
| `regionMinArea` | `f32` | The fewest cells that a region keeps, in cells. |
| `regionMergeArea` | `f32` | The cells under which a region merges into a larger one, in cells. |
| `edgeMaxLength` | `f32` | The longest edge of the outline of a polygon. |
| `edgeMaxError` | `f32` | How far the outline of a polygon strays from the outline of its cells. |
| `polygonMaxVertices` | `u32` | The most corners of a polygon, from 3 to 6. |
| `detailSampleDistance` | `f32` | The distance between the samples of the height of the surface. |
| `detailSampleMaxError` | `f32` | How far the surface strays from the samples. |
| `partition` | `enum<Partition3D>` | How the walkable cells split into regions. |
| `tileSize` | `f32` | The width of a tile, in cells. |
| `filterLowObstacles` | `bool` | Whether low obstacles that an agent climbs are walkable. |
| `filterLedges` | `bool` | Whether the edges of drops higher than a climb are cut off. |
| `filterLowCeilings` | `bool` | Whether cells under ceilings lower than an agent are cut off. |
| `obstacles` | `bool` | Whether the mesh takes obstacles that carve it while it runs. |
| `maxObstacles` | `u32` | The most obstacles at once. |
| `hasBounds` | `bool` | Whether `bounds` limits the mesh, while the bounds of the geometry do otherwise. |
| `bounds` | `box3d` | The box that the mesh covers, in meters. |

### `haylen.navigation3d.Crowd3D`

An interface. The part of a crowd that the backend of its mesh holds, which moves the agents of the crowd over the mesh. The engine checks every value before it reaches the crowd and calls it on the frame thread, only with agents that the crowd holds and filters that it added, and the crowd keeps what it needs of its mesh alive. A crowd of the engine that a plugin calls checks every value as the crowds of scripts do and fails with `invalid` for one out of its range. The C++ layer calls it through `navigation3d::Crowd3DClient` and implements it through `navigation3d::Crowd3DProvider`.

In Lua: Scripts reach the part of a crowd through the methods of the `Crowd3D` that `haylen.navigation3d` makes, which checks every value before it reaches the backend.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `addFilter(filter: struct<AreaCosts3D>)` | `u32` | `frame` | `invalid`, `unsupported` | Adds a filter after the default filter 0 and returns its index. |
| `setFilter(index: u32, filter: struct<AreaCosts3D>)` | Nothing | `frame` | `invalid`, `unsupported` | Replaces a filter. |
| `addAgent(agent: struct<Agent>)` | `u32` | `frame` | `invalid`, `unsupported` | Adds an agent at the point of the mesh closest to its position to a crowd that has room for it. |
| `setAgent(agent: u32, values: struct<Agent>)` | Nothing | `frame` | `invalid`, `unsupported` | Gives an agent new values where it is. It keeps its position, its velocity, its target and its path, and the position of the values is not read. |
| `removeAgent(agent: u32)` | `bool` | `frame` | `invalid` | Removes an agent and returns whether the crowd held it. |
| `hasAgent(agent: u32)` | `bool` | `frame` | None | Returns whether the crowd holds an agent. |
| `readAgents(agents: sink<AgentMotion>)` | Nothing | `frame` | None | Writes every agent with its position and velocity into the sink, in an order that changes only when an agent is added or removed. |
| `setTarget(agent: u32, target: vec3)` | `bool` | `frame` | `invalid` | Sends an agent to the point of the mesh near a target and returns whether a polygon is near it. |
| `setVelocity(agent: u32, velocity: vec3)` | Nothing | `frame` | `invalid` | Moves an agent at a velocity instead of toward its target. |
| `clearTarget(agent: u32)` | Nothing | `frame` | `invalid` | Stops an agent. |
| `setPosition(agent: u32, position: vec3)` | `bool` | `frame` | `invalid` | Moves an agent to the point of the mesh closest to a position at once and returns whether a polygon is near it. |
| `completeLink(agent: u32)` | `bool` | `frame` | `invalid` | Lets an agent that waits at the start of a link go on from its end and returns whether it waited there. |
| `step(deltaSeconds: f32)` | Nothing | `frame` | `invalid`, `failed` | Moves every agent over a step of time, through the jobs of `haylen.core.Jobs` where the crowd spreads its work. |
| `getAgent(agent: u32)` | `struct<AgentFacts>` | `frame` | `invalid` | Returns where an agent is and what it does. |
| `readLinkEntries(entries: sink<LinkEntry>)` | Nothing | `frame` | None | Writes the agents that reached a link in the last step into the sink. |
| `drawDebug(target: object<debug.DebugDraw>)` | Nothing | `frame` | None | Draws the agents, their paths and their targets through a debug drawing. |
| `release()` | Nothing | `frame` | None | Lets go of the crowd, which its holder calls once. |

#### The enum `Crowd3D.AgentState` of navigation3d

What an agent of a crowd does.

| Value | Description |
| --- | --- |
| `walking` | It walks on the mesh. |
| `onLink` | It crosses a link. |
| `invalid` | It is not on the mesh. |

#### The enum `Crowd3D.Avoidance` of navigation3d

How carefully an agent picks a velocity that avoids the others.

| Value | Description |
| --- | --- |
| `none` | It walks straight at them. |
| `low` | It samples few velocities. |
| `medium` | It samples more velocities. |
| `high` | It samples the most velocities. |

#### The enum `Crowd3D.LinkTraversal` of navigation3d

How an agent crosses a link.

| Value | Description |
| --- | --- |
| `automatic` | By the kind of the link, at once for a teleport, on an arc of `jumpHeight` for a jump and at `climbSpeed` for a ladder. |
| `manual` | It stops at the start of the link until `completeLink`. |

#### The struct `Crowd3D.Options` of navigation3d

The size of a crowd, which the engine checked.

| Field | Type | Description |
| --- | --- | --- |
| `maxAgents` | `u32` | The most agents at once. |
| `maxAgentRadius` | `f32` | The largest radius of an agent, in meters. |
| `pathBudget` | `u32` | The most search steps that the path requests of all agents take in each step. |

#### The struct `Crowd3D.Agent` of navigation3d

An agent that the engine checked, in meters and seconds.

| Field | Type | Description |
| --- | --- | --- |
| `position` | `vec3` | Where the agent starts. |
| `radius` | `f32` | The radius. |
| `height` | `f32` | The height. |
| `maxSpeed` | `f32` | The top speed, in meters per second. |
| `maxAcceleration` | `f32` | The acceleration, in meters per second squared. |
| `collisionRange` | `f32` | How far the agent looks for walls and agents, which is 12 times the radius for zero. |
| `pathOptimizationRange` | `f32` | How far ahead the agent shortens its corridor, which is 30 times the radius for zero. |
| `separationWeight` | `f32` | How strongly the agent keeps apart from the others while `separation` is set. |
| `avoidance` | `enum<Avoidance>` | How carefully the agent avoids the others. |
| `anticipateTurns` | `bool` | Whether the agent slows before turns. |
| `optimizeVisibility` | `bool` | Whether the agent skips corners that it sees past. |
| `optimizeTopology` | `bool` | Whether the agent shortens its corridor through the polygons around it. |
| `separation` | `bool` | Whether the agent keeps apart from the others. |
| `filter` | `u32` | The filter that `addFilter` added, 0 for the default one. |
| `linkTraversal` | `enum<LinkTraversal>` | How the agent crosses links. |
| `jumpHeight` | `f32` | The height of the arc of a jump. |
| `climbSpeed` | `f32` | The speed on a ladder, in meters per second. |

#### The struct `Crowd3D.AgentFacts` of navigation3d

Where an agent is and what it does.

| Field | Type | Description |
| --- | --- | --- |
| `position` | `vec3` | The position, in meters. |
| `velocity` | `vec3` | The velocity, in meters per second. |
| `state` | `enum<AgentState>` | What the agent does. |
| `partial` | `bool` | Whether the path to the target ends short of it. |
| `hasTarget` | `bool` | Whether the agent has a target. |
| `target` | `vec3` | The target, in meters. |

#### The struct `Crowd3D.AgentMotion` of navigation3d

An agent with its position and velocity.

| Field | Type | Description |
| --- | --- | --- |
| `agent` | `u32` | The agent. |
| `position` | `vec3` | The position, in meters. |
| `velocity` | `vec3` | The velocity, in meters per second. |

#### The struct `Crowd3D.LinkEntry` of navigation3d

An agent that reached a link in the last step.

| Field | Type | Description |
| --- | --- | --- |
| `agent` | `u32` | The agent. |
| `link` | `u32` | The link. |
| `kind` | `enum<LinkKind3D>` | How the agent crosses it. |
| `start` | `vec3` | Where the link starts, in meters. |
| `end` | `vec3` | Where the link ends, in meters. |

### `haylen.navigation3d.NavMesh3D`

An interface. The part of a navigation mesh that its backend holds: its polygons, links and obstacles, the queries over them and the rebuilds of its tiles. The engine checks every value before it reaches the mesh and calls it on the frame thread, except `encode`, `getFacts` and `readAreas`, which may run on any thread while nothing changes the mesh. A mesh of the engine that a plugin calls checks every value as the meshes of scripts do and fails with `invalid` for one out of its range. The C++ layer calls it through `navigation3d::NavMesh3DClient` and implements it through `navigation3d::NavMesh3DProvider`.

In Lua: Scripts reach the part of a mesh through the methods of the `NavMesh3D` that `haylen.navigation3d` makes, which checks every value before it reaches the backend.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `encode(pieces: sink<Piece>)` | Nothing | `any` | `failed` | Writes the file of the mesh into the sink, in one piece or more, which `decode` of the backend reads. |
| `getFacts()` | `struct<Facts>` | `any` | None | Returns what the mesh keeps from its bake on. |
| `readAreas(areas: sink<Area>)` | Nothing | `any` | None | Writes the names of the areas of the mesh into the sink from area 1 on. |
| `getCounts()` | `struct<Counts>` | `frame` | None | Returns how much the mesh holds now. |
| `findNearest(point: vec3, query: struct<Query>)` | `struct<Location>` | `frame` | `invalid`, `unsupported` | Returns the point of the mesh closest to a point within the search extents. |
| `findPath(start: vec3, goal: vec3, query: struct<Query>, points: sink<PathPoint>)` | `struct<PathFacts>` | `frame` | `invalid`, `unsupported` | Writes the straight path from the start to the goal into the sink, turning only at corners, and returns how it reaches the goal. |
| `raycast(start: vec3, end: vec3, query: struct<Query>)` | `struct<Hit>` | `frame` | `invalid`, `unsupported` | Casts a ray along the surface from the start toward the end seen from above, which hits at the start when the start is not within the search extents. |
| `moveAlongSurface(start: vec3, end: vec3, query: struct<Query>)` | `struct<Location>` | `frame` | `invalid`, `unsupported` | Moves from the start toward the end along the surface, sliding along the walls that it meets, and returns where it stopped, or no point when the start is off the mesh. |
| `findDistanceToWall(point: vec3, radius: f32, query: struct<Query>)` | `struct<WallHit>` | `frame` | `invalid`, `unsupported` | Returns the closest wall within a radius of a point. |
| `findRandomPoint(seed: u64, query: struct<Query>)` | `struct<Location>` | `frame` | `invalid`, `unsupported` | Returns a point of the mesh where every square meter is as likely as any other, or no point for a mesh without polygons that the filter passes. |
| `findRandomPointAround(center: vec3, radius: f32, seed: u64, query: struct<Query>)` | `struct<Location>` | `frame` | `invalid`, `unsupported` | Returns a point within a radius of a center that the center reaches, where every square meter is as likely as any other. |
| `addObstacle(obstacle: struct<Obstacle>)` | `u32` | `frame` | `invalid`, `unsupported` | Adds an obstacle to a mesh baked with `obstacles` that has room for it and returns its id, while its tiles rebuild in the next `update`. |
| `setObstacle(id: u32, obstacle: struct<Obstacle>)` | Nothing | `frame` | `invalid`, `unsupported` | Moves or changes an obstacle that the mesh holds. |
| `removeObstacle(id: u32)` | `bool` | `frame` | `invalid` | Removes an obstacle and returns whether the mesh held it. |
| `getObstacle(id: u32)` | `struct<FoundObstacle>` | `frame` | `invalid` | Returns an obstacle. |
| `addLink(link: struct<Link3D>)` | `u32` | `frame` | `invalid`, `unsupported` | Adds a link and returns its id, while the links of the geometry of the bake take the ids from 1 on in their order. |
| `removeLink(id: u32)` | `bool` | `frame` | `invalid` | Removes a link and returns whether the mesh held it. |
| `getLink(id: u32)` | `struct<FoundLink>` | `frame` | `invalid` | Returns a link. |
| `rebuild(geometry: struct<Geometry3D>, area: box3d)` | Nothing | `frame` | `invalid`, `unsupported` | Marks the tiles that an area of new geometry reaches, which rebuild in the next `update`. |
| `update()` | Nothing | `frame` | `failed` | Starts the rebuilds of the marked tiles, through the jobs of `haylen.core.Jobs` where the mesh spreads its work, and places the tiles that finished. |
| `whenUpToDate(done: callback<Settled>)` | Nothing | `frame` | None | Calls back on the frame thread once no tile waits to rebuild, at once when none waits, or once a rebuild failed. |
| `readTriangles(triangles: sink<Triangle>)` | Nothing | `frame` | None | Writes the triangles of the surface of the mesh into the sink, such as to draw the mesh. |
| `drawDebug(target: object<debug.DebugDraw>)` | Nothing | `frame` | None | Draws the polygons, links and obstacles through a debug drawing. |
| `createCrowd(options: struct<Crowd3D.Options>)` | `object<Crowd3D>` | `frame` | `invalid`, `unsupported` | Makes the part of a crowd that walks the mesh. |
| `release()` | Nothing | `frame` | None | Lets go of the mesh, which its holder calls once, while the crowds of the mesh may stay. |

#### The enum `NavMesh3D.PathStatus` of navigation3d

How a path reaches its goal.

| Value | Description |
| --- | --- |
| `complete` | It ends at the goal. |
| `partial` | It ends at the point closest to the goal that the start reaches. |
| `outside` | It has no points, because the start or the goal is not within the search extents of the mesh. |

#### The enum `NavMesh3D.ObstacleShape` of navigation3d

The shape of an obstacle.

| Value | Description |
| --- | --- |
| `cylinder` | An upright cylinder of `radius` and `height` that stands on `position`. |
| `box` | A box of `halfExtents` around `position`, turned by `yaw` around the vertical axis. |

#### The struct `NavMesh3D.Query` of navigation3d

How a query searches the mesh, which the engine checked.

| Field | Type | Description |
| --- | --- | --- |
| `filter` | `struct<AreaCosts3D>` | The costs of the areas and the areas that the query never enters. |
| `searchExtents` | `vec3` | How far from a point the query looks for the mesh along each axis, in meters. |
| `maxNodes` | `u32` | The most polygons that a search visits. |
| `maxPolygons` | `u32` | The most polygons of a corridor. |
| `maxPoints` | `u32` | The most points of a path. |

#### The struct `NavMesh3D.Location` of navigation3d

A point on the mesh, or no point.

| Field | Type | Description |
| --- | --- | --- |
| `found` | `bool` | Whether the query found a point. |
| `position` | `vec3` | The point, in meters. |
| `polygon` | `u64` | The polygon of the point. |
| `area` | `u32` | The area of the polygon. |

#### The struct `NavMesh3D.PathPoint` of navigation3d

A point of a path.

| Field | Type | Description |
| --- | --- | --- |
| `position` | `vec3` | The point, in meters. |
| `link` | `u32` | The link that starts at the point, or 0. |

#### The struct `NavMesh3D.PathFacts` of navigation3d

How a path reaches its goal.

| Field | Type | Description |
| --- | --- | --- |
| `status` | `enum<PathStatus>` | How the path reaches its goal. |
| `length` | `f32` | The length of the path, in meters. |

#### The struct `NavMesh3D.Hit` of navigation3d

Where a ray along the surface stopped, or no hit when it reached its end.

| Field | Type | Description |
| --- | --- | --- |
| `hit` | `bool` | Whether the ray stopped before its end. |
| `point` | `vec3` | Where it stopped, in meters. |
| `normal` | `vec3` | The normal of the wall that it hit. |
| `distance` | `f32` | The distance from the start, in meters. |
| `fraction` | `f32` | The share of the way from the start to the end. |
| `polygon` | `u64` | The last polygon that the ray crossed. |

#### The struct `NavMesh3D.WallHit` of navigation3d

The closest wall within a radius of a point, or no wall.

| Field | Type | Description |
| --- | --- | --- |
| `found` | `bool` | Whether a wall is within the radius. |
| `distance` | `f32` | The distance to the wall, in meters. |
| `position` | `vec3` | The closest point of the wall, in meters. |
| `normal` | `vec3` | The direction from the wall toward the point. |

#### The struct `NavMesh3D.Obstacle` of navigation3d

An obstacle that carves the mesh, which the engine checked, in meters and radians.

| Field | Type | Description |
| --- | --- | --- |
| `shape` | `enum<ObstacleShape>` | The shape. |
| `position` | `vec3` | The base of a cylinder or the center of a box. |
| `radius` | `f32` | The radius of a cylinder. |
| `height` | `f32` | The height of a cylinder. |
| `halfExtents` | `vec3` | The half extents of a box. |
| `yaw` | `f32` | The turn of a box around the vertical axis. |

#### The struct `NavMesh3D.FoundObstacle` of navigation3d

An obstacle, or no obstacle.

| Field | Type | Description |
| --- | --- | --- |
| `found` | `bool` | Whether the mesh holds the obstacle. |
| `obstacle` | `struct<Obstacle>` | The obstacle. |

#### The struct `NavMesh3D.FoundLink` of navigation3d

A link, or no link.

| Field | Type | Description |
| --- | --- | --- |
| `found` | `bool` | Whether the mesh holds the link. |
| `link` | `struct<Link3D>` | The link. |

#### The struct `NavMesh3D.Counts` of navigation3d

How much the mesh holds now.

| Field | Type | Description |
| --- | --- | --- |
| `polygons` | `u32` | The polygons. |
| `obstacles` | `u32` | The obstacles. |
| `links` | `u32` | The links. |
| `pendingTiles` | `u32` | The tiles that wait to rebuild. |
| `upToDate` | `bool` | Whether no tile waits to rebuild and every link joined the mesh. |

#### The struct `NavMesh3D.Facts` of navigation3d

What a mesh keeps from its bake on.

| Field | Type | Description |
| --- | --- | --- |
| `settings` | `struct<BakeSettings3D>` | The settings that it baked with. |
| `bounds` | `box3d` | The box that it covers, in meters. |
| `tiles` | `u32` | The tiles. |

#### The struct `NavMesh3D.Area` of navigation3d

The name of an area.

| Field | Type | Description |
| --- | --- | --- |
| `name` | `string` | The name. |

#### The struct `NavMesh3D.Piece` of navigation3d

A piece of the bytes of a file.

| Field | Type | Description |
| --- | --- | --- |
| `data` | `bytes` | The bytes. |

#### The struct `NavMesh3D.Triangle` of navigation3d

A triangle of the surface of a mesh.

| Field | Type | Description |
| --- | --- | --- |
| `a` | `vec3` | The first corner, in meters. |
| `b` | `vec3` | The second corner, in meters. |
| `c` | `vec3` | The third corner, in meters. |
| `area` | `u32` | The area of the triangle. |

#### The struct `NavMesh3D.Settled` of navigation3d

How the rebuilds of a mesh ended.

| Field | Type | Description |
| --- | --- | --- |
| `failure` | `string` | The sentence of the rebuild that failed, or empty when every tile rebuilt. |

### `haylen.navigation3d.Backend3D`

An interface. A backend of 3D navigation by name, such as the built-in `recast`, which bakes the navigation meshes of an app from geometry, reads the files that its meshes wrote, and makes the part of each mesh that answers its queries and moves its crowds. The engine checks every value before it reaches the backend. The C++ layer calls it through `navigation3d::Backend3DClient` and implements it through `navigation3d::Backend3DProvider`.

In Lua: Backends bake on the workers of the task pool, where Lua never runs, and scripts bake meshes with `navigation3d.buildNavMesh` and `navigation3d.buildNavMeshAsync`, which take the backend that the key `navigation3d.backend` of `haylen.json` chooses.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `getName()` | `string` | `any` | None | Returns the name that apps choose the backend by, such as `recast`. |
| `bake(geometry: struct<Geometry3D>, settings: struct<BakeSettings3D>)` | `object<NavMesh3D>` | `any` | `invalid`, `unsupported` | Bakes a mesh from geometry that holds triangles, on the calling thread, which is a worker of the task pool or the frame thread, failing with `invalid` for geometry that the backend cannot bake. |
| `decode(bytes: bytes, file: string)` | `object<NavMesh3D>` | `any` | `invalid` | Reads the bytes of a file that `encode` of a mesh of this backend wrote, failing with `invalid` and a sentence that names the file for bytes that are damaged or that another backend or version wrote. |

### `haylen.navigation3d.Backends3D`

A registry service. The backends that bake the 3D navigation meshes of an app, by name, with the built-in `recast` among them. The key `navigation3d.backend` of `haylen.json` chooses the backend of new meshes, which is the first one added without it, and a mesh that a backend made stays usable after the backend leaves. The C++ layer calls it through `navigation3d::Backends3DClient` and implements it through `navigation3d::Backends3DProvider`.

In Lua: Backends bake on the workers of the task pool, where Lua never runs, and scripts bake meshes with `navigation3d.buildNavMesh` and `navigation3d.buildNavMeshAsync`, which take the backend that the key `navigation3d.backend` of `haylen.json` chooses.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `add(backend: object<Backend3D>, owner: owner)` | `handle<Backend>` | `frame` | `invalid`, `stale` | Adds a backend under the owner, failing with `invalid` for a name that another backend holds. |
| `remove(backend: handle<Backend>)` | Nothing | `frame` | `stale` | Removes a backend. |
| `find(name: string)` | `object<Backend3D>` | `frame` | `notFound` | Returns the backend of a name, such as the built-in `recast` that a backend of a plugin wraps, which stays valid while the backend is added. |

## The context net

The network of the app, which the built-in plugin `haylen.net` provides: the WebSockets and the TCP sockets that it opens on the event loop of the engine, whose events it delivers at the start of every frame and whose connections it reports on the event bus, the peers of the sessions of players, which every transport implements, and the transports, matchmakers and authenticators that plugins add by name.

The Lua modules that bind the context through its clients, whose names follow the verbs of the Lua API: `haylen.net`.

### `haylen.net.Peer`

An interface. The connection of one player to a session of players, which matchmaking and the network models use without knowing what carries the bytes: a server with its clients, or members that all reach each other. Every transport of the engine and of plugins implements it on the frame thread. The one who holds the peer lets it go once with `release`, which leaves the session, and no call reaches it after that. The C++ layer calls it through `net::PeerClient` and implements it through `net::PeerProvider`.

In Lua: the module `haylen.net` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `getLocalPlayer()` | `u32` | `frame` | None | Answers the ID of the player of this peer, which is above 0 and unique in its session. |
| `getRole()` | `enum<Role>` | `frame` | None | Answers the place of this peer in its session. |
| `getMaxMessageSize(channel: enum<Channel>)` | `u64` | `frame` | None | Answers the largest message that one send carries on a channel. |
| `send(player: u32, channel: enum<Channel>, data: bytes)` | Nothing | `frame` | `failed` | Sends a message to a player that the peer reaches. It fails for a player that the peer does not reach and for a message larger than the largest one of its channel. |
| `receive(events: sink<Event>)` | Nothing | `frame` | None | Writes every event that arrived since the last call, in the order they arrived. |
| `getStats(player: u32)` | `struct<Stats>` | `frame` | `failed` | Answers how the connection to a player that the peer reaches performs. |
| `disconnect(player: u32)` | Nothing | `frame` | `failed` | Ends the connection to a player that the peer reaches, which then leaves: a server drops a client, and a client leaves its session by naming the server. |
| `release()` | Nothing | `frame` | None | Leaves the session without reporting anything more and lets the object go. |

#### The enum `Peer.Role` of net

The place of a peer in its session.

| Value | Description |
| --- | --- |
| `server` | The peer serves the session, and every client reaches it. |
| `client` | The peer reaches the server of the session alone. |
| `member` | The peer is a member of a session where every member reaches every other, such as a match that rolls back. |

#### The enum `Peer.Channel` of net

How a channel delivers its messages.

| Value | Description |
| --- | --- |
| `reliableOrdered` | Every message arrives once, in the order it was sent. |
| `reliableUnordered` | Every message arrives once, in any order. |
| `unreliable` | A message arrives at most once, in any order, or never, which suits a state that the next message replaces. |

#### The enum `Peer.EventKind` of net

What happened in the session.

| Value | Description |
| --- | --- |
| `joined` | A player became reachable. |
| `left` | A player is no longer reachable. A message to it is lost or fails until the next call of `receive`, and fails from then on. |
| `received` | A message of a player arrived. |

#### The struct `Peer.Event` of net

What happened in the session, with what it carries.

| Field | Type | Description |
| --- | --- | --- |
| `kind` | `enum<EventKind>` | What happened. |
| `player` | `u32` | The player that joined, left or sent the message. |
| `channel` | `enum<Channel>` | The channel of a message that arrived. |
| `data` | `bytes` | The bytes of a message that arrived, which stay valid while the sink runs. |
| `address` | `string` | The numeric address of a player that joined, which a server hears where its transport knows it and which stays valid while the sink runs, or an empty text. |

#### The struct `Peer.Stats` of net

How the connection to a player performs.

| Field | Type | Description |
| --- | --- | --- |
| `roundTrip` | `f64` | The seconds that a message and its answer take. |
| `loss` | `f32` | The share of the packets to the player that the network lost, from 0 to 1. |
| `sentBytes` | `u64` | The bytes of the messages sent to the player. |
| `receivedBytes` | `u64` | The bytes of the messages received from the player. |
| `relayed` | `bool` | Whether a server between the two players carries the messages, such as the one of their lobby, where the transport knows it. |

### `haylen.net.Transport`

An interface. A way to open the peers of sessions of players that a plugin adds to `Transports` under a name, such as the network of a store or the relay of a cloud service, so the code of a game opens its peer by the name of a transport and runs on whichever one the app picks. The C++ layer calls it through `net::TransportClient` and implements it through `net::TransportProvider`.

In Lua: the module `haylen.net` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `open(role: enum<Peer.Role>, options: variant)` | `object<Peer>` | `frame` | `invalid`, `unsupported`, `failed` | Opens a peer with a role and the options of the transport and answers it at once. The peer then reports the players it reaches through `receive`, such as a client that hears its server join once it connected, or leave when it could not. It fails with `unsupported` for a role that the transport does not serve and with `invalid` for options that it does not take. |

### `haylen.net.Lobby`

An interface. The place of one player in a lobby of a matchmaker, where players meet before a match, which reports what happens to the lobby through the callback that `hostLobby` or `joinLobby` of its matchmaker took, on the frame thread. Once it entered, a lobby reports `ownerChanged` with its owner and `joined` with every member, its own player among them, before anything else. The one who opened it lets it go once with `release`, which leaves the lobby without reporting anything more, and no call reaches it after that. The C++ layer calls it through `net::LobbyClient` and implements it through `net::LobbyProvider`.

In Lua: the module `haylen.net` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `setData(data: variant)` | Nothing | `frame` | `invalid`, `failed` | Replaces the data of the lobby, a map of texts, numbers and booleans that searches filter by, which only its owner changes. Every member hears `dataChanged` once the matchmaker took it. |
| `release()` | Nothing | `frame` | None | Leaves the lobby without reporting anything more and lets the object go. |

#### The enum `Lobby.EventKind` of net

What happened to the lobby.

| Value | Description |
| --- | --- |
| `entered` | The player entered the lobby, whose ID, invite code, size and data the event carries. |
| `failed` | The player could not enter the lobby, for the reason that the event carries, and the lobby reports nothing more. |
| `joined` | A member joined the lobby. |
| `left` | A member left the lobby. |
| `dataChanged` | The owner changed the data of the lobby. |
| `ownerChanged` | Another member owns the lobby, such as when its owner left. |
| `closed` | The player is no longer in the lobby, such as when the owner removed it or the matchmaker ended the lobby, and the lobby reports nothing more. |

#### The struct `Lobby.Event` of net

What happened to the lobby, with what it carries, which stays valid while the callback runs.

| Field | Type | Description |
| --- | --- | --- |
| `kind` | `enum<EventKind>` | What happened. |
| `lobby` | `string` | The ID of the lobby, which `entered` carries. |
| `code` | `string` | The code that invites a player to the lobby, which `entered` carries, or an empty text when the matchmaker has no codes. |
| `member` | `string` | The ID of the member that joined, left or owns the lobby now, and of the player of this lobby for `entered`. |
| `name` | `string` | The name that the member shows, which `joined` carries. |
| `maxMembers` | `u32` | The most members of the lobby, which `entered` carries. |
| `data` | `variant` | The data of the lobby, a map of texts, numbers and booleans, which `entered` and `dataChanged` carry. |
| `message` | `string` | The sentence of `failed` and the reason of `closed`. |

### `haylen.net.Matchmaker`

An interface. A service where players meet before a match, which a plugin adds to `Matchmakers` under a name, such as the lobbies of a store or of a cloud service. A player hosts a lobby, finds lobbies or joins one by its ID or its invite code, and the members of a lobby then reach each other through a transport. The C++ layer calls it through `net::MatchmakerClient` and implements it through `net::MatchmakerProvider`.

In Lua: the module `haylen.net` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `hostLobby(events: callback<Lobby.Event>, options: struct<LobbyOptions>)` | `object<Lobby>` | `frame` | `invalid`, `unsupported`, `failed` | Opens a new lobby that the player owns and answers its place at once, which reports `entered` once the matchmaker made the lobby, or `failed`. |
| `joinLobby(lobby: string, events: callback<Lobby.Event>)` | `object<Lobby>` | `frame` | `invalid`, `failed` | Joins a lobby by its ID or its invite code and answers the place of the player at once, which reports `entered` once the player joined, or `failed`, such as for a lobby that is full or gone. |
| `findLobbies(filter: variant, done: callback<Found>)` | Nothing | `frame` | `invalid`, `failed` | Searches the lobbies that the player may join and calls the callback once on the frame thread with what it found. |

#### The enum `Matchmaker.Visibility` of net

Who finds a lobby.

| Value | Description |
| --- | --- |
| `public` | Every player finds the lobby. |
| `friends` | The friends of its members find the lobby, where the matchmaker knows friends, and others join it by its ID or its code. |
| `private` | No search finds the lobby, and players join it by its ID or its code alone. |

#### The struct `Matchmaker.LobbyOptions` of net

The lobby that a player hosts.

| Field | Type | Description |
| --- | --- | --- |
| `maxMembers` | `u32` | The most members of the lobby, the host among them. |
| `visibility` | `enum<Visibility>` | Who finds the lobby. |
| `data` | `variant` | The data of the lobby, a map of texts, numbers and booleans that searches filter by, or null for none. |

#### The struct `Matchmaker.LobbyInfo` of net

A lobby that a search found.

| Field | Type | Description |
| --- | --- | --- |
| `lobby` | `string` | The ID of the lobby, which `joinLobby` takes. |
| `members` | `u32` | The members of the lobby now. |
| `maxMembers` | `u32` | The most members of the lobby. |
| `data` | `variant` | The data of the lobby, a map. |

#### The struct `Matchmaker.Found` of net

The answer of a search for lobbies, which stays valid while the callback runs.

| Field | Type | Description |
| --- | --- | --- |
| `lobbies` | `list<struct<LobbyInfo>>` | The lobbies that the search found, with room for one more member. |
| `message` | `string` | The sentence of a search that failed, or an empty text. |

### `haylen.net.Authenticator`

An interface. A way to sign the player in that a plugin adds to `Authenticators` under a name, such as the account of a store or of a cloud service. The ticket of a sign-in proves the account to the backend of the game, which then lets the player in, such as with a connect token for its servers. The C++ layer calls it through `net::AuthenticatorClient` and implements it through `net::AuthenticatorProvider`.

In Lua: the module `haylen.net` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `signIn(options: variant, done: callback<SignIn>)` | Nothing | `frame` | `invalid`, `failed` | Signs the player in, which may show the screens of the service, and calls the callback once on the frame thread with how it ended. |
| `signOut()` | Nothing | `frame` | `failed` | Signs the player out. |

#### The enum `Authenticator.Outcome` of net

How a sign-in ended.

| Value | Description |
| --- | --- |
| `signedIn` | The player signed in. |
| `cancelled` | The player turned the sign-in down. |
| `failed` | The sign-in failed, for the reason of its message. |

#### The struct `Authenticator.SignIn` of net

How a sign-in ended, with the account, which stays valid while the callback runs.

| Field | Type | Description |
| --- | --- | --- |
| `outcome` | `enum<Outcome>` | How the sign-in ended. |
| `account` | `string` | The ID of the account, which stays the same for the player. |
| `name` | `string` | The name that the player shows. |
| `ticket` | `bytes` | The proof of the account for the backend of the game, which may be empty. |
| `message` | `string` | The sentence of a sign-in that failed, or an empty text. |

### `haylen.net.HttpInterceptor`

An interface. A step that every HTTP request of the engine passes through, which a plugin adds to `HttpInterceptors`, such as one that signs requests in, answers them from a cache or writes them to a log. It prepares each request before it leaves, in the order the interceptors were added, and hears how each one ended. It runs on the frame thread, so a request made on another thread leaves once the next poll of the event loop prepared it. The C++ layer calls it through `net::HttpInterceptorClient` and implements it through `net::HttpInterceptorProvider`.

In Lua: the module `haylen.net` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `prepare(request: u64, info: struct<Http.Request>)` | Nothing | `frame` | `failed`, `unsupported` | Reads a request before it leaves and changes it through `setHeader`, `removeHeader` and `setUrl` of `haylen.net.Http`, or answers it with `answer`, while the call runs. A request that an interceptor answered reaches no server and no later interceptor. |
| `complete(info: struct<Http.Request>, answer: struct<Http.Answer>)` | Nothing | `frame` | `failed`, `unsupported` | Hears how a request ended, whether a server or an interceptor answered it. A request whose body its caller streams hands over its status and headers with an empty body. |

### `haylen.net.Sockets`

A singleton service. The sockets of one engine, which the plugin keeps alive until they close and closes when the app stops. The C++ layer calls it through `net::SocketsClient` and implements it through `net::SocketsProvider`.

In Lua: the module `haylen.net` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `getOpenSocketCount()` | `u64` | `frame` | None | Counts the WebSockets and the TCP sockets that have not closed yet. |

#### The event `Sockets.WebSocketConnected` of net

A WebSocket connected, at its first connection or after it reconnected.

| Field | Type | Description |
| --- | --- | --- |
| `url` | `string` | The address of the WebSocket. |
| `protocol` | `string` | The subprotocol that the server picked, which is empty when it picked none. |

#### The event `Sockets.WebSocketDisconnected` of net

A WebSocket lost its connection, because either side closed it or the network failed.

| Field | Type | Description |
| --- | --- | --- |
| `url` | `string` | The address of the WebSocket. |
| `code` | `i32` | The close code, such as `1000` for a normal close or `1006` for a connection that dropped without one. |
| `reason` | `string` | The reason that the side that closed gave, which may be empty. |

#### The event `Sockets.WebSocketReconnecting` of net

A WebSocket that reconnects waits before its next attempt.

| Field | Type | Description |
| --- | --- | --- |
| `url` | `string` | The address of the WebSocket. |
| `attempt` | `i32` | The number of the next attempt, from 1. |
| `delay` | `f32` | The wait before the attempt, in seconds. |

### `haylen.net.Transports`

A registry service. The transports that plugins add by name, which open the peers of sessions of players next to the sessions of the engine. The C++ layer calls it through `net::TransportsClient` and implements it through `net::TransportsProvider`.

In Lua: the module `haylen.net` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `add(name: string, transport: object<Transport>, owner: owner)` | `handle<Transport>` | `frame` | `invalid`, `stale` | Adds a transport under a name and an owner, whose end removes it. |
| `remove(transport: handle<Transport>)` | Nothing | `frame` | `stale` | Removes a transport, so `find` no longer answers it, while what it opened before stays with whoever holds it. |
| `find(name: string)` | `object<Transport>` | `frame` | `notFound` | Finds the transport of a name. |

### `haylen.net.Matchmakers`

A registry service. The matchmakers that plugins add by name, where players meet before a match. The C++ layer calls it through `net::MatchmakersClient` and implements it through `net::MatchmakersProvider`.

In Lua: the module `haylen.net` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `add(name: string, matchmaker: object<Matchmaker>, owner: owner)` | `handle<Matchmaker>` | `frame` | `invalid`, `stale` | Adds a matchmaker under a name and an owner, whose end removes it. |
| `remove(matchmaker: handle<Matchmaker>)` | Nothing | `frame` | `stale` | Removes a matchmaker, so `find` no longer answers it, while what it opened before stays with whoever holds it. |
| `find(name: string)` | `object<Matchmaker>` | `frame` | `notFound` | Finds the matchmaker of a name. |

### `haylen.net.Authenticators`

A registry service. The authenticators that plugins add by name, which sign the player in. The C++ layer calls it through `net::AuthenticatorsClient` and implements it through `net::AuthenticatorsProvider`.

In Lua: the module `haylen.net` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `add(name: string, authenticator: object<Authenticator>, owner: owner)` | `handle<Authenticator>` | `frame` | `invalid`, `stale` | Adds an authenticator under a name and an owner, whose end removes it. |
| `remove(authenticator: handle<Authenticator>)` | Nothing | `frame` | `stale` | Removes an authenticator, so `find` no longer answers it, while what it opened before stays with whoever holds it. |
| `find(name: string)` | `object<Authenticator>` | `frame` | `notFound` | Finds the authenticator of a name. |

### `haylen.net.Http`

A singleton service. The HTTP client of the engine, which sends requests on the event loop through the HTTP stack of each platform and passes each one through the interceptors of `HttpInterceptors`, as the files of the network and every request of plugins do. The C++ layer calls it through `net::HttpClient` and implements it through `net::HttpProvider`.

In Lua: the module `haylen.net` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `send(info: struct<Request>, done: callback<Answer>)` | `u64` | `frame` | `invalid`, `unsupported` | Sends a request and answers once on the frame thread with its whole response, which the client holds in memory up to the most bytes of the request. |
| `cancel(request: u64)` | Nothing | `frame` | None | Cancels a request, which then answers with `cancelled`, while a request that already ended stays as it ended. |
| `setHeader(request: u64, name: string, value: string)` | Nothing | `frame` | `invalid`, `stale` | Sets a header of the request that an interceptor prepares, in place of every header of the same name in any case. |
| `removeHeader(request: u64, name: string)` | Nothing | `frame` | `stale` | Removes every header of a name in any case from the request that an interceptor prepares. |
| `setUrl(request: u64, url: string)` | Nothing | `frame` | `invalid`, `stale` | Sends the request that an interceptor prepares to another address. |
| `answer(request: u64, response: struct<Response>)` | Nothing | `frame` | `stale`, `unsupported` | Answers the request that an interceptor prepares with a response of its own, such as one from a cache, so the request reaches no server. |

#### The enum `Http.Failure` of net

Why a request ended without its whole response.

| Value | Description |
| --- | --- |
| `none` | The request ended with its whole response, whatever its status. |
| `invalid` | The client refused the request, such as one without a timeout. |
| `unavailable` | The platform sends no HTTP request. |
| `offline` | The server could not be reached. |
| `interrupted` | The connection ended during the body. |
| `tls` | The secure connection failed. |
| `timeout` | The request took longer than its timeout. |
| `cancelled` | The request was cancelled. |
| `tooLarge` | The body is larger than the most bytes that the request takes. |
| `redirect` | The request was redirected, which it refuses. |
| `callback` | A callback of the request failed. |

#### The struct `Http.Request` of net

A request to send.

| Field | Type | Description |
| --- | --- | --- |
| `method` | `string` | The method, such as `GET` or `POST`. |
| `url` | `string` | The address, which starts with `http://` or `https://`. |
| `headers` | `variant` | The headers, a list in which each header is a list of its name and its value, in the order they are sent or arrived. |
| `body` | `bytes` | The body, which is empty for none. |
| `timeout` | `f32` | The seconds that the whole request takes at most, above 0. |
| `maxResponseBytes` | `u64` | The most bytes of the body of the response. |

#### The struct `Http.Response` of net

The response of a server or of an interceptor.

| Field | Type | Description |
| --- | --- | --- |
| `status` | `i32` | The status, such as `200` or `404`. |
| `url` | `string` | The address of the response after the redirects that the client followed. |
| `headers` | `variant` | The headers, a list in which each header is a list of its name and its value, in the order they are sent or arrived. |
| `body` | `bytes` | The body. |

#### The struct `Http.Answer` of net

How a request ended, which stays valid while the callback runs.

| Field | Type | Description |
| --- | --- | --- |
| `failure` | `enum<Failure>` | Why the request ended without its whole response, or `none`. |
| `message` | `string` | The sentence of the failure, or an empty text. |
| `response` | `struct<Response>` | The response, whatever its status, when the failure is `none`. |

### `haylen.net.HttpInterceptors`

A registry service. The interceptors that plugins add to every HTTP request of the engine, in the order they were added. The C++ layer calls it through `net::HttpInterceptorsClient` and implements it through `net::HttpInterceptorsProvider`.

In Lua: the module `haylen.net` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `add(name: string, interceptor: object<HttpInterceptor>, owner: owner)` | `handle<HttpInterceptor>` | `frame` | `invalid`, `stale` | Adds an interceptor under a name and an owner, whose end removes it. Requests that already left keep the interceptors they passed. |
| `remove(interceptor: handle<HttpInterceptor>)` | Nothing | `frame` | `stale` | Removes an interceptor, which prepares no request after. |
| `find(name: string)` | `object<HttpInterceptor>` | `frame` | `notFound` | Finds the interceptor of a name. |

## The context nodes

The nodes of the engine, which the built-in plugin `haylen.nodes` provides: the one registry of the component types that the nodes of both dimensions hold, where the built-in types and the types of plugins register alike and where saved scenes and scripts find them by name. A type of a plugin receives the nodes of its components as objects of the registered type of the nodes of their dimension, `Node2D` with its transform in 2D and `Node3D` in 3D, whose properties `haylen.core.Types` reads and writes.

The Lua modules that bind the context through its clients, whose names follow the verbs of the Lua API: `haylen.nodes`, `haylen.nodes2d`, `haylen.nodes3d`.

#### The enum `Phase` of nodes

The phases of the frame that the nodes plugin runs the components in.

| Value | Description |
| --- | --- |
| `fixedUpdate` | With every fixed step, after the scenes step. |
| `update` | Before the scenes update. |
| `lateUpdate` | After the scenes update and before they update late, where what moves nodes runs, such as a body. |
| `afterTransforms` | After the scenes and the scripts updated late and the trees placed their nodes in the world, where what follows the world place of its node runs, such as a light or a sound. |

### `haylen.nodes.ComponentType`

An interface. A component type that a plugin adds, such as a spinner or a health bar, whose components each hold an object of the registered type of its values, which the type makes and destroys and whose properties the engine reads and writes through the accessors of that type. The object of the type stays usable until it destroyed the last component it made, which a tree outside a world keeps until the tree goes. The C++ layer calls it through `nodes::ComponentTypeClient` and implements it through `nodes::ComponentTypeProvider`.

In Lua: The values of a component of this interface are objects of a type that a plugin of C or C++ registers with its accessors, while a script adds its own component types with `nodes.addComponentType` of `haylen.nodes`, whose values the engine keeps and whose script runs once for each phase with every node that it ran.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `create(options: struct<Component>)` | `instance` | `frame` | `failed`, `unsupported` | Makes the values of a new component with the default values of the type, which the engine then writes the options of the component into. |
| `destroy(component: instance)` | Nothing | `frame` | None | Destroys the values of a component that left its node. |
| `run(phase: enum<Phase>, batch: struct<Batch>)` | Nothing | `frame` | `failed`, `unsupported` | Runs the components of one tree in a phase that the type names, once for every tree, so a type never runs once for each node. The call changes no component of the tree, while it moves the nodes through their properties. |
| `isAnimating(components: list<instance>)` | `bool` | `frame` | None | Tells whether a component whose node is on moves by itself, such as an animator that plays, so an app that redraws on change keeps drawing while it moves. |

#### The struct `ComponentType.Component` of nodes

What the engine tells of a component that a type makes.

| Field | Type | Description |
| --- | --- | --- |
| `name` | `string` | The name of the type of the component, which tells the types apart when one object of a plugin serves several. |

#### The struct `ComponentType.Batch` of nodes

The components of one tree that a phase runs, those whose nodes are on in the hierarchy, in the order of the components of the type in the tree.

| Field | Type | Description |
| --- | --- | --- |
| `seconds` | `f32` | The time of the phase in seconds, the fixed step or the time of the frame. |
| `components` | `list<instance>` | The values of each component. |
| `nodes` | `list<instance>` | The node of each component, an object of the registered type `Node2D` or `Node3D` of the dimension of the tree, which stays valid during the call. |

### `haylen.nodes.ComponentTypes`

A registry service. The component types that plugins add to the nodes of both dimensions, which apps add to nodes, saved scenes name and scripts find by name like the built-in types, such as `{"spinner": {"speed": 2}}` in the components of a node. The C++ layer calls it through `nodes::ComponentTypesClient` and implements it through `nodes::ComponentTypesProvider`.

In Lua: the module `haylen.nodes` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `add(name: string, description: struct<Description>, component: object<ComponentType>, owner: owner)` | `handle<ComponentType>` | `frame` | `invalid`, `notFound`, `stale`, `unsupported` | Adds a component type under an owner whose end removes it, which takes its components out of the trees of every world. |
| `remove(component: handle<ComponentType>)` | Nothing | `frame` | `stale` | Removes a component type, which takes its components out of the trees of every world. |

#### The struct `ComponentTypes.Description` of nodes

What a component type holds and when it runs.

| Field | Type | Description |
| --- | --- | --- |
| `type` | `u32` | The id of the registered type of the values of one component, which `haylen.core.Types` gave. Its properties marked `serialize` are the options of a component, which saving writes. |
| `dimensions` | `list<u32>` | The dimensions whose nodes take the type, each 2 or 3. |
| `phases` | `list<enum<Phase>>` | The phases of the frame that the type runs its components in. |
| `group` | `string` | The group of the type, such as `drawable2d` for what a 2D node shows, of which a node holds at most one component, or empty for a type of no group. |

### `haylen.nodes.Origins3D`

A singleton service. The origins of the trees of 3D nodes of the worlds of the engine: the point of the world in 64 bits that the zero of each tree stands for, which moves near the camera of a world of many kilometers together with the nodes, the bodies, the meshes and the sounds, so nothing shakes far from zero. A tree is named by its key, the property `tree` of the registered type `Node3D`. The C++ layer calls it through `nodes::Origins3DClient` and implements it through `nodes::Origins3DProvider`.

In Lua: A script reaches the origin of a tree through the tree itself, with `tree.origin`, `tree:shiftOrigin`, `tree:followOrigin`, `tree:toGlobal` and `tree:toLocal` of `haylen.nodes3d`, and hears its moves as the event `originShifted` of `haylen.events`.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `getOrigin(tree: u64)` | `dvec3` | `frame` | `notFound` | Reads the origin of a tree. A position of the tree added to it is a place in the world, which no move of the origin changes. |
| `shift(tree: u64, offset: dvec3)` | Nothing | `frame` | `notFound`, `invalid`, `failed` | Moves the origin of a tree by an offset, so every position in the tree is smaller by it while everything keeps its place in the world, and publishes `OriginShifted`. It fails with `failed` while the components of the tree run, inside a step of its physics world and from a listener of the event. |
| `follow(tree: u64, node: u64, distance: f32, step: f32)` | Nothing | `frame` | `notFound`, `invalid` | Keeps the origin of a tree near one of its nodes from now on: at the start of a fixed step in which the node is farther from the origin than the distance, the origin moves to it by whole steps on each axis. The origin stays while the node is gone. |
| `unfollow(tree: u64)` | Nothing | `frame` | `notFound` | Leaves the origin of a tree where it is from now on. |

#### The event `Origins3D.OriginShifted` of nodes

The origin of a tree of 3D nodes moved. The nodes, the physics world, the render world, the sounds of the nodes and the listener stand at their new positions already, so a listener moves the positions that it keeps itself, such as the camera of a view, an emitter or a target, by taking the offset away from them.

| Field | Type | Description |
| --- | --- | --- |
| `tree` | `u64` | The key of the tree. |
| `world` | `u32` | The number of the world of the tree. |
| `origin` | `dvec3` | The place of the origin in the world now, in meters. |
| `offset` | `dvec3` | How far the origin moved, by which every position in the space of the tree is smaller. |
| `restored` | `bool` | Whether the tree went back to a saved state that stood at another origin, whose other saved parts bring their own positions back. |

## The context particles2d

The particles of 2D, which the built-in plugin `haylen.particles2d` provides, with the modules that plugins add by name: each one changes the particles of the emitters that name it in every update, such as a wind, a vortex or a swarm that the options of an emitter cannot express.

The Lua modules that bind the context through its clients, whose names follow the verbs of the Lua API: `haylen.particles2d`.

### `haylen.particles2d.Module`

An interface. A module of particles that a plugin adds by name, which the emitters that name it in their `modules` run in every update, in the order they name them, after they moved their particles and before they remove the particles whose lives ended, so a module that moves the age of a particle to its lifetime ends it, and its sub-emitters of deaths fire. An emitter that simulates on the CPU calls `update`, and one that simulates on the GPU runs the compute program of `getKernel`. The C++ layer calls it through `particles2d::ModuleClient` and implements it through `particles2d::ModuleProvider`.

In Lua: An emitter runs its modules in every update over the arrays of its particles, which a call across the Lua boundary would make the hottest path of the particles, so scripts name the modules of plugins in the `modules` of an emitter through `haylen.particles2d`.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `update(step: struct<Step>)` | Nothing | `frame` | `failed`, `unsupported` | Changes the particles of an emitter for one update. |
| `getKernel()` | `bytes` | `frame` | None | Returns the shader package that holds the compute program of the module, which an emitter that simulates on the GPU runs over its particles in each update in the place of `update`, as `docs/2d/particles.md` describes, and which includes `haylen/particles2d.glsl`. A module without one runs on the CPU alone, and an emitter that simulates on the GPU refuses it. |
| `getKernelProgram()` | `string` | `frame` | None | Returns the name of the compute program of the module in the shader package that `getKernel` returns. |

#### The struct `Module.Step` of particles2d

The particles of one emitter in one update, as views of the arrays of the emitter, which hold the live particles from the first item on, in the order they were born, and which stay valid for the call alone. Positions are in the units of the world, or relative to the emitter for an emitter in local space.

| Field | Type | Description |
| --- | --- | --- |
| `deltaSeconds` | `f32` | The seconds of the update. |
| `count` | `u32` | How many particles live, which is how many items of each view the module reads and writes. |
| `center` | `vec2` | The position of the emitter in the space of its particles, which is the origin for an emitter in local space. |
| `positions` | `view` | The positions of the particles, two 32-bit floats each, which the module may change. |
| `velocities` | `view` | The velocities of the particles in units per second, two 32-bit floats each, which the module may change. |
| `ages` | `view` | The seconds that each particle has lived, a 32-bit float each, which the module may change. |
| `lifetimes` | `view` | The seconds that each particle lives, a 32-bit float each, which the module reads. |

### `haylen.particles2d.Modules`

A registry service. The modules of particles that plugins add by name, which emitters name in the `modules` of their options and of the `.particles` files of their effects. The C++ layer calls it through `particles2d::ModulesClient` and implements it through `particles2d::ModulesProvider`.

In Lua: the module `haylen.particles2d` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `add(name: string, module: object<Module>, owner: owner)` | `handle<Module>` | `frame` | `invalid`, `stale` | Adds a module under a name until its owner ends or it is removed. |
| `remove(module: handle<Module>)` | Nothing | `frame` | `stale` | Removes a module, and an emitter that still names it fails at its next update with a sentence that names the module. |
| `find(name: string)` | `object<Module>` | `frame` | `notFound` | Finds a module by its name. |

## The context particles3d

The particles of 3D, which the built-in plugin `haylen.particles3d` provides, with the modules that plugins add by name: each one changes the particles of the emitters that name it in every update, such as a wind, a vortex or a swarm that the options of an emitter cannot express.

The Lua modules that bind the context through its clients, whose names follow the verbs of the Lua API: `haylen.particles3d`.

### `haylen.particles3d.Module`

An interface. A module of particles that a plugin adds by name, which the emitters that name it in their `modules` run in every update, in the order they name them, after they moved their particles and before they remove the particles whose lives ended, so a module that moves the age of a particle to its lifetime ends it, and its sub-emitters of deaths fire. The C++ layer calls it through `particles3d::ModuleClient` and implements it through `particles3d::ModuleProvider`.

In Lua: An emitter runs its modules in every update over the arrays of its particles, which a call across the Lua boundary would make the hottest path of the particles, so scripts name the modules of plugins in the `modules` of an emitter through `haylen.particles3d`.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `update(step: struct<Step>)` | Nothing | `frame` | `failed`, `unsupported` | Changes the particles of an emitter for one update. |

#### The struct `Module.Step` of particles3d

The particles of one emitter in one update, as views of the arrays of the emitter, which hold the live particles from the first item on, in the order they were born, and which stay valid for the call alone. Positions are in meters in the world, or relative to the emitter for an emitter in local space.

| Field | Type | Description |
| --- | --- | --- |
| `deltaSeconds` | `f32` | The seconds of the update. |
| `count` | `u32` | How many particles live, which is how many items of each view the module reads and writes. |
| `center` | `vec3` | The position of the emitter in the space of its particles, which is the origin for an emitter in local space. |
| `positions` | `view` | The positions of the particles in meters, three 32-bit floats each, which the module may change. |
| `velocities` | `view` | The velocities of the particles in meters per second, three 32-bit floats each, which the module may change. |
| `ages` | `view` | The seconds that each particle has lived, a 32-bit float each, which the module may change. |
| `lifetimes` | `view` | The seconds that each particle lives, a 32-bit float each, which the module reads. |

### `haylen.particles3d.Modules`

A registry service. The modules of particles that plugins add by name, which emitters name in the `modules` of their options and of the `.particles3d` files of their effects. The C++ layer calls it through `particles3d::ModulesClient` and implements it through `particles3d::ModulesProvider`.

In Lua: the module `haylen.particles3d` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `add(name: string, module: object<Module>, owner: owner)` | `handle<Module>` | `frame` | `invalid`, `stale` | Adds a module under a name until its owner ends or it is removed. |
| `remove(module: handle<Module>)` | Nothing | `frame` | `stale` | Removes a module, and an emitter that still names it fails at its next update with a sentence that names the module. |
| `find(name: string)` | `object<Module>` | `frame` | `notFound` | Finds a module by its name. |

## The context physics2d

The 2D physics of the engine, which the built-in plugin `haylen.physics2d` provides: the backends that simulate the worlds of an app, which plugins add and the app chooses by name, the simulation of one world with its bodies, joints and parts as handles, the shapes of bodies as handles, and the step hooks and helpers that plugins add to the worlds.

The Lua modules that bind the context through its clients, whose names follow the verbs of the Lua API: `haylen.physics2d`.

#### The struct `StatePiece2D` of physics2d

A piece of a saved state.

| Field | Type | Description |
| --- | --- | --- |
| `data` | `bytes` | The bytes, which the receiver appends to the state. |

### `haylen.physics2d.ContactFilter2D`

An interface. Takes part in the contacts of a simulation on the threads of its step, many at once, as the contact listeners of a world do: it tells whether two bodies whose filters collide may touch and changes the material of a contact that begins or continues. The C++ layer calls it through `physics2d::ContactFilter2DClient` and implements it through `physics2d::ContactFilter2DProvider`.

In Lua: A simulation asks its filter on the threads of its step, where Lua never runs, and scripts refuse contacts through the groups and masks of `haylen.physics2d`.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `validate(first: handle<Body>, second: handle<Body>)` | `bool` | `any` | None | Tells whether two bodies may touch in this step. |
| `adjust(contact: struct<ContactFilter2D.Contact>, material: struct<ContactFilter2D.ContactMaterial>)` | `struct<ContactFilter2D.ContactMaterial>` | `any` | `unsupported` | Returns the material of a contact that begins or continues, which comes with its normal, approach speed and points, whose impulses are still zero. |

#### The struct `ContactFilter2D.ContactPoint` of physics2d

A point where two bodies touch.

| Field | Type | Description |
| --- | --- | --- |
| `point` | `vec2` | The point in the world. |
| `separation` | `f32` | How far the bodies are apart at the point, negative where they overlap. |
| `normalImpulse` | `f32` | The impulse that pushes the bodies apart. |
| `tangentImpulse` | `f32` | The impulse of the friction. |

#### The struct `ContactFilter2D.Contact` of physics2d

A contact of two bodies, whose handles are 0 for a part that is gone. An event of a sensor names the sensor first and the visitor second, without points.

| Field | Type | Description |
| --- | --- | --- |
| `first` | `handle<Body>` | The first body. |
| `second` | `handle<Body>` | The second body. |
| `firstChild` | `i32` | The child of the compound of the first body that touches, or -1. |
| `secondChild` | `i32` | The child of the compound of the second body that touches, or -1. |
| `normal` | `vec2` | The direction from the first body to the second. |
| `speed` | `f32` | The speed of the approach. |
| `points` | `list<struct<ContactPoint>>` | The points where the bodies touch. |

#### The struct `ContactFilter2D.ContactMaterial` of physics2d

The friction and restitution of one contact, which start as the bodies combine their own.

| Field | Type | Description |
| --- | --- | --- |
| `friction` | `f32` | The friction. |
| `restitution` | `f32` | The bounce. |

### `haylen.physics2d.CharacterMotion2D`

An interface. The motion of a character, which a simulation makes around the kinematic body that follows it. The character checks every value before it reaches the motion and calls it on the thread that steps the world, between steps and only while its body lives. The C++ layer calls it through `physics2d::CharacterMotion2DClient` and implements it through `physics2d::CharacterMotion2DProvider`.

In Lua: The motion of a character runs inside its simulation on the thread that steps the world, and scripts move characters through `haylen.physics2d`.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `move(delta: vec2)` | `struct<State>` | `any` | None | Moves the character by the delta, pushes the dynamic bodies it walks into and moves its body after it. |
| `setPosition(value: vec2)` | `struct<State>` | `any` | None | Teleports the character and its body and finds the ground under it. |
| `clip(velocity: vec2)` | `vec2` | `any` | None | Takes out of a velocity what walls, ceilings and ground stop. |
| `leaveGround()` | Nothing | `any` | None | Forgets the ground, as the character starts to drop through the platform it stands on. |
| `getGround()` | `struct<Ground>` | `any` | None | Returns the ground under the feet. |
| `configure(options: struct<Options>)` | Nothing | `any` | `unsupported` | Takes the slope and the floor distance. |
| `saveState(bytes: sink<StatePiece2D>)` | Nothing | `any` | None | Writes what the motion keeps between moves, such as the ground it stands on, into the sink. |
| `restoreState(state: bytes)` | `u64` | `any` | `invalid` | Takes back what `saveState` wrote from the front of the bytes and returns how many it read, failing with `invalid` for bytes that end first. |
| `hashState(hash: u64)` | `u64` | `any` | None | Mixes what the motion keeps between moves bit for bit into a 64-bit FNV-1a hash and returns it. |
| `release()` | Nothing | `any` | None | Ends the motion, which the character calls once. |

#### The enum `CharacterMotion2D.GroundState` of physics2d

What a character stands on.

| Value | Description |
| --- | --- |
| `onGround` | Ground that the character stands on. |
| `onSteepGround` | Ground too steep to stand on. |
| `inAir` | No ground. |

#### The struct `CharacterMotion2D.State` of physics2d

Where the character stands after a move or a teleport, and what it touches.

| Field | Type | Description |
| --- | --- | --- |
| `position` | `vec2` | Where the character stands. |
| `grounded` | `bool` | Whether it stands on ground. |
| `onWall` | `bool` | Whether it touches a wall. |
| `onCeiling` | `bool` | Whether it touches a ceiling. |

#### The struct `CharacterMotion2D.Ground` of physics2d

The ground under the feet.

| Field | Type | Description |
| --- | --- | --- |
| `state` | `enum<GroundState>` | What the character stands on. |
| `position` | `vec2` | The point of the ground. |
| `normal` | `vec2` | The normal of the ground. |
| `velocity` | `vec2` | The velocity of the ground. |
| `body` | `handle<Body>` | The body that the character stands on, or 0. |

#### The struct `CharacterMotion2D.Options` of physics2d

The settings of a character that change while it lives.

| Field | Type | Description |
| --- | --- | --- |
| `maxSlopeAngle` | `f32` | The steepest ground in radians that the character stands on. |
| `floorDistance` | `f32` | How far below the feet the character finds the ground. |

### `haylen.physics2d.Simulation2D`

An interface. The simulation of one 2D world, which a backend makes, in the world units of the settings of the world. The world checks every value before it reaches the simulation and calls it on the thread that steps the world, so a simulation trusts its input and needs no lock of its own, except the casts of rays, `findBodies` and `castLine`, which the threads of a batch of rays and of the senses run side by side while nothing changes the simulation. A body, a joint and a part are handles that name them while they live and never name what comes after them. The C++ layer calls it through `physics2d::Simulation2DClient` and implements it through `physics2d::Simulation2DProvider`.

In Lua: The world calls its simulation on the threads of its steps and queries, where Lua never runs, and scripts reach the simulation through the worlds, bodies and joints of `haylen.physics2d`.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `step(deltaSeconds: f32)` | Nothing | `any` | None | Releases the bodies that drop through one-way platforms once their time ends, advances the world by the time in the sub-steps of its settings and destroys the joints whose load passed their break limits. |
| `readEvents(kind: enum<Event>, contacts: sink<ContactFilter2D.Contact>)` | Nothing | `any` | None | Writes the events of a kind of the last step into the sink. |
| `readJointBreaks(breaks: sink<Break>)` | Nothing | `any` | None | Writes the joints that the last step broke into the sink. |
| `readMoves(moves: sink<Move>)` | Nothing | `any` | None | Writes the bodies that the last step moved into the sink. |
| `setContactFilter(filter: object<ContactFilter2D>)` | Nothing | `any` | None | Takes the filter that takes part in the contacts of the steps, or an object without its table for none, which the world changes only between steps. |
| `configure(options: struct<Settings>)` | Nothing | `any` | `unsupported` | Takes the settings that may change while the world lives: the gravity, the sub-steps, continuous collision, sleep, the speed limit, the tuning of contacts and the thresholds of bounces and hits. A negative speed keeps the speed that the simulation runs with. Turning sleep off wakes every body, and the other changes wake none. |
| `getSettings()` | `struct<Settings>` | `any` | None | Returns the settings that the simulation runs with, where each speed that the world left to the backend holds the value the backend chose. |
| `wakeAll()` | Nothing | `any` | None | Wakes every body. |
| `getStats()` | `struct<Stats>` | `any` | None | Returns what the world holds and how long its last step took. |
| `getActiveBodyCount()` | `u64` | `any` | None | Returns the bodies that are awake. |
| `drawDebug(target: object<debug.DebugDraw>)` | Nothing | `frame` | None | Draws the shapes, joints and contacts in world units through a debug drawing. |
| `computeStateHash()` | `u64` | `any` | None | Hashes the whole state of the simulation bit for bit, in the units the backend holds it in and in an order that the same steps always give: the transforms, velocities and sleep of every body, the time it still drops through one-way platforms and the loads of every joint, naming bodies and joints by ids that leave out the world, so two simulations built in the same order hash alike. |
| `saveState(bytes: sink<StatePiece2D>)` | Nothing | `any` | None | Writes everything that the next step reads into the sink, in pieces that the caller appends in order: every body with its transform, velocities, sleep timer and island, every part and contact with the impulses that warm the solver, every joint with its impulses, the settings and what the simulation keeps of its own. |
| `restoreState(state: bytes)` | `bool` | `any` | None | Takes back a state that `saveState` wrote in a simulation of the same layout, so the steps after it run as they ran after the save, bit for bit, and returns false for a state it cannot read to its end, after which the simulation may hold a part of it. |
| `computeLayoutHash()` | `u64` | `any` | None | Hashes which bodies, parts and joints the simulation holds, with its scale and the changes of the materials, filters, sensor flags and events of its bodies, so a state restores only into a simulation that holds the same. |
| `addBody(options: struct<BodyOptions>)` | `handle<Body>` | `any` | `invalid`, `unsupported` | Makes a body of options that the world checked, failing with `invalid` and a sentence that says what to change when the simulation cannot build a part of the shape at its scale, which leaves no body behind. |
| `destroyBody(body: handle<Body>)` | Nothing | `any` | None | Destroys a body with its joints. |
| `isBodyValid(body: handle<Body>)` | `bool` | `any` | None | Tells whether a body lives. |
| `getBodySlot(body: handle<Body>)` | `u64` | `any` | None | Returns the place of a body below the count of bodies that the simulation ever held at once, which the world keeps data of each body at. |
| `getBodyType(body: handle<Body>)` | `enum<BodyType>` | `any` | None | Returns how a body moves. |
| `setBodyType(body: handle<Body>, type: enum<BodyType>)` | Nothing | `any` | None | Changes how a body moves. |
| `getBodyTransform(body: handle<Body>)` | `struct<Transform>` | `any` | None | Returns where a body stands. |
| `setBodyTransform(body: handle<Body>, transform: struct<Transform>)` | Nothing | `any` | `unsupported` | Moves a body at once. |
| `moveBody(body: handle<Body>, target: struct<Transform>, seconds: f32)` | Nothing | `any` | `unsupported` | Gives a body the velocities that bring it to the target in the time. |
| `getBodyVector(body: handle<Body>, which: enum<BodyVector>)` | `vec2` | `any` | None | Returns a vector of a body. |
| `setBodyLinearVelocity(body: handle<Body>, value: vec2)` | Nothing | `any` | None | Sets the velocity of the center of mass of a body. |
| `getBodyValue(body: handle<Body>, which: enum<BodyValue>)` | `f32` | `any` | None | Returns a number of a body. |
| `setBodyValue(body: handle<Body>, which: enum<BodyValue>, value: f32)` | Nothing | `any` | None | Sets a number of a body. |
| `hasBodyFlag(body: handle<Body>, which: enum<BodyFlag>)` | `bool` | `any` | None | Tells whether a switch of a body is on. |
| `enableBodyFlag(body: handle<Body>, which: enum<BodyFlag>)` | Nothing | `any` | None | Turns a switch of a body on. |
| `disableBodyFlag(body: handle<Body>, which: enum<BodyFlag>)` | Nothing | `any` | None | Turns a switch of a body off. |
| `hasFastRotation(body: handle<Body>)` | `bool` | `any` | None | Tells whether a body was made with fast rotation, which only `addBody` sets. |
| `getMotionLocks(body: handle<Body>)` | `struct<MotionLocks>` | `any` | None | Returns the motions that a body never makes. |
| `setMotionLocks(body: handle<Body>, locks: struct<MotionLocks>)` | Nothing | `any` | `unsupported` | Sets the motions that a body never makes. |
| `getMassData(body: handle<Body>)` | `struct<MassData>` | `any` | None | Returns the mass of a body. |
| `setMassData(body: handle<Body>, mass: struct<MassData>)` | Nothing | `any` | `unsupported` | Sets the mass of a body. |
| `resetMass(body: handle<Body>)` | Nothing | `any` | None | Takes the mass, the center of mass and the inertia of a body from its parts again. |
| `getVelocityAt(body: handle<Body>, point: vec2)` | `vec2` | `any` | None | Returns the velocity of a point of a body. |
| `pushBody(body: handle<Body>, push: struct<Push>)` | Nothing | `any` | `unsupported` | Applies a force or an impulse to a body. |
| `turnBody(body: handle<Body>, turn: struct<Turn>)` | Nothing | `any` | `unsupported` | Applies a torque or an angular impulse to a body. |
| `setDroppingThrough(body: handle<Body>, seconds: f32)` | Nothing | `any` | None | Lets a body pass through every one-way platform for the time and wakes it, and through a platform it is still inside after that until it leaves it. |
| `isDroppingThrough(body: handle<Body>)` | `bool` | `any` | None | Tells whether a body passes through one-way platforms now. |
| `setBodyShape(body: handle<Body>, shape: struct<BodyShape>)` | Nothing | `any` | `invalid`, `unsupported` | Builds the parts of a new shape or sensor flag of a body again, which give the body the mass of their density and area, or gives the parts it has a new material, filter or events, failing with `invalid` as `addBody` does and leaving the body with the shape it had. |
| `addChild(body: handle<Body>, compound: handle<Shape>)` | Nothing | `any` | `invalid` | Takes the compound of a body with one more child at its end, building only the parts of that child, so the contacts of the other children go on, failing with `invalid` as `addBody` does and leaving the body with the shape it had. |
| `removeChild(body: handle<Body>, compound: handle<Shape>, index: u32)` | Nothing | `any` | None | Takes the compound of a body without the child at the index, destroying only its parts, so the contacts of the other children go on. |
| `collectOverlaps(body: handle<Body>, bodies: sink<BodyEntry>)` | Nothing | `any` | None | Writes the bodies inside the sensor parts of a body now into the sink, each once. |
| `getBodyBounds(body: handle<Body>)` | `rect` | `any` | None | Returns the bounds of the parts of a body in the world. |
| `readBodyContacts(body: handle<Body>, contacts: sink<ContactFilter2D.Contact>)` | Nothing | `any` | None | Writes the contacts of the parts of a body that touch now into the sink, each read from the body, which comes first. |
| `isTouching(body: handle<Body>)` | `bool` | `any` | None | Tells whether a part of a body touches another body now. |
| `readBodyOutlines(body: handle<Body>, outlines: sink<Outline>)` | Nothing | `any` | None | Writes the outlines of the parts of a body in the world into the sink. |
| `readParts(body: handle<Body>, space: enum<Space>, parts: sink<Part>)` | Nothing | `any` | None | Writes the parts of a body into the sink. |
| `overlapParts(area: rect, space: enum<Space>, parts: sink<Part>)` | Nothing | `any` | None | Writes the parts of every body whose bounds overlap the rectangle into the sink, sensors and every category included. |
| `applyWind(part: handle<Part>, wind: struct<Wind>)` | Nothing | `any` | `unsupported` | Pushes a circle, capsule or polygon part with the air that passes it, by the size it shows that air, and turns the lift of the push across the wind. |
| `getClosestPoint(body: handle<Body>, point: vec2)` | `struct<ClosestPoint>` | `any` | None | Returns the point of the solid parts of a body closest to a point. |
| `isSolidPolygon(points: list<vec2>)` | `bool` | `any` | None | Tells whether a convex polygon of at most 8 corners is wide enough to make a part of a body at the scale of the world. |
| `toWorldPoint(body: handle<Body>, local: vec2)` | `vec2` | `any` | None | Turns a point in the space of a body into the world. |
| `toLocalPoint(body: handle<Body>, point: vec2)` | `vec2` | `any` | None | Turns a point in the world into the space of a body. |
| `toWorldVector(body: handle<Body>, local: vec2)` | `vec2` | `any` | None | Turns a vector in the space of a body into the world. |
| `addJoint(options: struct<JointOptions>)` | `handle<Joint>` | `any` | `invalid`, `unsupported` | Makes a joint of options that the world checked, failing with `invalid` and a sentence that says what to change for a joint that the simulation cannot hold at its scale. |
| `destroyJoint(joint: handle<Joint>)` | Nothing | `any` | None | Destroys a joint. |
| `isJointValid(joint: handle<Joint>)` | `bool` | `any` | None | Tells whether a joint lives. |
| `getJointType(joint: handle<Joint>)` | `enum<JointType>` | `any` | None | Returns what a joint keeps. |
| `getJointBodies(joint: handle<Joint>)` | `struct<JointBodies>` | `any` | None | Returns the bodies of a joint. |
| `collectBodyJoints(body: handle<Body>, joints: sink<JointEntry>)` | Nothing | `any` | None | Writes the joints of a body into the sink. |
| `getJointValue(joint: handle<Joint>, which: enum<JointValue>)` | `f32` | `any` | None | Returns a number of a joint. |
| `setJointValue(joint: handle<Joint>, which: enum<JointValue>, value: f32)` | Nothing | `any` | None | Sets a number of a joint and wakes its bodies. |
| `getJointVector(joint: handle<Joint>, which: enum<JointVector>)` | `vec2` | `any` | None | Returns a point or a vector of a joint. |
| `setJointVector(joint: handle<Joint>, which: enum<JointVector>, value: vec2)` | Nothing | `any` | None | Sets a point or a vector of a joint and wakes its bodies. |
| `getJointLoad(joint: handle<Joint>)` | `struct<Load>` | `any` | None | Returns the load that a joint holds. |
| `getConstraintSpring(joint: handle<Joint>)` | `struct<Spring>` | `any` | None | Returns the spring of the constraint of a joint. |
| `setConstraintSpring(joint: handle<Joint>, spring: struct<Spring>)` | Nothing | `any` | `unsupported` | Sets the spring of the constraint of a joint and wakes its bodies. |
| `getJointSpring(joint: handle<Joint>)` | `struct<Spring>` | `any` | None | Returns the spring of a joint. |
| `setJointSpring(joint: handle<Joint>, spring: struct<Spring>)` | Nothing | `any` | `unsupported` | Sets the spring of a joint and wakes its bodies. |
| `getJointMotor(joint: handle<Joint>)` | `struct<Motor>` | `any` | None | Returns the motor of a joint. |
| `setJointMotor(joint: handle<Joint>, motor: struct<Motor>)` | Nothing | `any` | `unsupported` | Sets the motor of a joint and wakes its bodies. |
| `setJointLimits(joint: handle<Joint>, lower: f32, upper: f32)` | Nothing | `any` | None | Sets the limits of a joint, turns them on and wakes its bodies. |
| `createCharacter(body: handle<Body>, options: struct<CharacterOptions>)` | `object<CharacterMotion2D>` | `any` | `invalid`, `unsupported` | Makes the motion of a character around its kinematic body of options that the character checked. |
| `castRay(ray: struct<Ray>, collect: enum<Collect>, filter: struct<QueryFilter>)` | `struct<Hit>` | `any` | `unsupported` | Returns the closest hit of a ray, or any hit, where a ray never hits a part it starts inside. |
| `castRayAll(ray: struct<Ray>, filter: struct<QueryFilter>, hits: sink<Hit>)` | Nothing | `any` | `unsupported` | Writes every hit of a ray into the sink in no order. |
| `castShape(cast: struct<ShapeCast>, collect: enum<Collect>, filter: struct<QueryFilter>)` | `struct<Hit>` | `any` | `unsupported` | Returns the closest hit of a shape that moves, or any hit, where a shape hits what it overlaps where it starts at the distance 0 with a zero normal. |
| `castShapeAll(cast: struct<ShapeCast>, filter: struct<QueryFilter>, hits: sink<Hit>)` | Nothing | `any` | `unsupported` | Writes every hit of a shape that moves into the sink in no order. |
| `overlapShape(shape: handle<Shape>, transform: struct<Transform>, filter: struct<QueryFilter>, bodies: sink<BodyEntry>)` | Nothing | `any` | `unsupported` | Writes the bodies that a shape overlaps where it stands into the sink, each once, in the order of their first part that the query found. |
| `queryPoint(point: vec2, filter: struct<QueryFilter>, bodies: sink<BodyEntry>)` | Nothing | `any` | `unsupported` | Writes the bodies with a part that holds the point into the sink, each once. |
| `queryCircle(circle: struct<Circle>, filter: struct<QueryFilter>, bodies: sink<BodyEntry>)` | Nothing | `any` | `unsupported` | Writes the bodies with a part that overlaps the circle into the sink, each once. |
| `queryRect(area: rect, filter: struct<QueryFilter>, bodies: sink<BodyEntry>)` | Nothing | `any` | `unsupported` | Writes the bodies with a part whose bounds overlap the rectangle into the sink, each once. |
| `pick(point: vec2, radius: f32, filter: struct<QueryFilter>, bodies: sink<BodyEntry>)` | Nothing | `any` | `unsupported` | Writes the bodies with a part within the radius of the point into the sink, each once and nearest first, where bodies that hold the point come first. |
| `findBodies(search: struct<Search>, found: sink<Nearby>)` | Nothing | `any` | `unsupported` | Writes each body other than the searching one that has a part whose category shares a bit with the mask and whose bounds reach within the reach of the center into the sink. |
| `castLine(line: struct<Line>)` | `handle<Body>` | `any` | `unsupported` | Returns the body of the first part on a line whose category shares a bit with the mask, other than the parts of the bodies that the line skips, or 0. |
| `getBodyCategory(body: handle<Body>)` | `u32` | `any` | None | Returns the category of the first part of a body, or 0 for a body without parts. |
| `release()` | Nothing | `any` | None | Ends the simulation with its bodies, joints and parts, which the world calls once. |

#### The enum `Simulation2D.BodyType` of physics2d

How a body moves.

| Value | Description |
| --- | --- |
| `static` | The body never moves. |
| `kinematic` | The body moves by its velocity and pushes dynamic bodies without feeling them. |
| `dynamic` | The body moves by the forces and contacts it feels. |

#### The enum `Simulation2D.BodyValue` of physics2d

A number of a body, which the world reads and sets.

| Value | Description |
| --- | --- |
| `angularVelocity` | The turn of the body in radians each second. |
| `linearDamping` | How fast the motion of the body fades. |
| `angularDamping` | How fast the turn of the body fades. |
| `gravityScale` | The share of the gravity that the body feels. |
| `continuousThreshold` | The share of its size that a body moves in one step before it sweeps against other bodies. |
| `sleepVelocity` | The speed below which the body falls asleep. |

#### The enum `Simulation2D.BodyVector` of physics2d

A vector of a body, of which the world sets only the linear velocity.

| Value | Description |
| --- | --- |
| `linearVelocity` | The velocity of the center of mass in world units each second. |
| `worldCenter` | The center of mass in the world. |

#### The enum `Simulation2D.BodyFlag` of physics2d

A switch of a body.

| Value | Description |
| --- | --- |
| `bullet` | The body sweeps against dynamic bodies too. |
| `awake` | The body moves in the next step. |
| `sleepEnabled` | The body may fall asleep. |
| `enabled` | The body takes part in the world. |

#### The enum `Simulation2D.PushKind` of physics2d

A push that lasts the next step, or one that changes the velocity at once.

| Value | Description |
| --- | --- |
| `force` | A force or a torque over the next step. |
| `impulse` | An impulse that changes the velocity at once. |

#### The enum `Simulation2D.JointType` of physics2d

What a joint keeps between its bodies.

| Value | Description |
| --- | --- |
| `fixed` | The bodies keep their places relative to each other. |
| `distance` | The bodies keep a length between two points. |
| `hinge` | The bodies turn around one point. |
| `slider` | The bodies slide along an axis. |
| `wheel` | A wheel turns and springs along an axis. |
| `target` | A body follows a point. |
| `motor` | A body follows an offset and an angle relative to the other. |
| `filter` | The bodies never touch. |

#### The enum `Simulation2D.MotorState` of physics2d

What the motor of a joint drives.

| Value | Description |
| --- | --- |
| `off` | The motor drives nothing. |
| `velocity` | The motor drives a velocity. |
| `position` | The motor drives a position on a spring. |

#### The enum `Simulation2D.JointValue` of physics2d

A number of a joint in world units, which the world checked the joint to have. The world sets only the break limits, the rest length and the angular offset.

| Value | Description |
| --- | --- |
| `linearSeparation` | How far the joint is from what it keeps. |
| `angularSeparation` | How far the joint is turned from what it keeps. |
| `breakForce` | The force that breaks the joint, infinite for none. |
| `breakTorque` | The torque that breaks the joint, infinite for none. |
| `angle` | The angle of a hinge. |
| `position` | The place of a slider or a wheel along its axis. |
| `length` | The length of a distance joint now. |
| `lower` | The lower limit. |
| `upper` | The upper limit. |
| `restLength` | The length that a distance joint keeps. |
| `motorForce` | The force of the motor in the last step. |
| `motorTorque` | The torque of the motor in the last step. |
| `angularOffset` | The angle that a motor joint keeps. |

#### The enum `Simulation2D.JointVector` of physics2d

A point or a vector of a joint in world units. The world sets only the target of a target joint and the linear offset of a motor joint.

| Value | Description |
| --- | --- |
| `point` | The point of the joint on its first body, in the world. |
| `secondPoint` | The point of the joint on its second body, in the world. |
| `target` | The point that a target joint follows. |
| `linearOffset` | The offset that a motor joint keeps. |

#### The enum `Simulation2D.Event` of physics2d

A kind of the events of the last step.

| Value | Description |
| --- | --- |
| `contactBegin` | Two bodies began to touch. |
| `contactEnd` | Two bodies stopped touching. |
| `contactHit` | Two bodies hit each other faster than the hit threshold. |
| `sensorBegin` | A body entered a sensor. |
| `sensorEnd` | A body left a sensor. |

#### The enum `Simulation2D.Collect` of physics2d

Which hit of a cast to return.

| Value | Description |
| --- | --- |
| `closest` | The closest hit. |
| `any` | The first hit that the cast finds. |

#### The enum `Simulation2D.Space` of physics2d

Whether the points of a part are in the space of its body or in the world.

| Value | Description |
| --- | --- |
| `body` | The space of the body. |
| `world` | The world. |

#### The enum `Simulation2D.PartKind` of physics2d

The kind of one piece of the shape of a body.

| Value | Description |
| --- | --- |
| `circle` | A circle around its one point. |
| `capsule` | A capsule between its two points. |
| `segment` | A segment between its two points. |
| `polygon` | A convex polygon of its points. |
| `chainSegment` | One segment of a chain between its two points. |

#### The struct `Simulation2D.Settings` of physics2d

The settings of a world, in world units, where a negative speed keeps the speed that the backend chooses.

| Field | Type | Description |
| --- | --- | --- |
| `gravity` | `vec2` | The gravity in world units each second squared. |
| `pixelsPerMeter` | `f32` | The world units of one meter. |
| `subSteps` | `i32` | The sub-steps of each step. |
| `threads` | `i32` | The threads that a step runs on. |
| `continuous` | `bool` | Whether fast bodies sweep against static bodies. |
| `sleepEnabled` | `bool` | Whether bodies at rest fall asleep. |
| `interpolate` | `bool` | Whether the world keeps the transforms of the last two steps. |
| `contactHertz` | `f32` | The stiffness of contacts in hertz. |
| `contactDampingRatio` | `f32` | The damping of contacts. |
| `contactPushSpeed` | `f32` | The most speed that pushes overlapping bodies apart. |
| `maxLinearSpeed` | `f32` | The most speed of a body. |
| `restitutionThreshold` | `f32` | The speed below which contacts do not bounce. |
| `hitThreshold` | `f32` | The speed above which contacts report hits. |

#### The struct `Simulation2D.Stats` of physics2d

What a world holds and how long its last step took.

| Field | Type | Description |
| --- | --- | --- |
| `bodies` | `i32` | The bodies. |
| `activeBodies` | `i32` | The bodies that are awake. |
| `shapes` | `i32` | The parts of the bodies. |
| `contacts` | `i32` | The contacts. |
| `joints` | `i32` | The joints. |
| `islands` | `i32` | The groups of bodies that touch or join. |
| `stepMilliseconds` | `f32` | The time of the last step. |
| `collideMilliseconds` | `f32` | The time of the collisions of the last step. |
| `solveMilliseconds` | `f32` | The time of the solver of the last step. |
| `continuousMilliseconds` | `f32` | The time of the sweeps of the last step. |
| `sleepMilliseconds` | `f32` | The time of the sleep of the last step. |
| `hookMilliseconds` | `f32` | The time of the step hooks of the last step, which the world measures. |

#### The struct `Simulation2D.Transform` of physics2d

Where a body stands.

| Field | Type | Description |
| --- | --- | --- |
| `position` | `vec2` | The origin of the body in the world. |
| `rotation` | `f32` | The turn of the body in radians. |

#### The struct `Simulation2D.Events` of physics2d

The events that the parts of a body report after each step.

| Field | Type | Description |
| --- | --- | --- |
| `contact` | `bool` | Whether the parts report the contacts that begin and end. |
| `hit` | `bool` | Whether the parts report hits. |
| `sensor` | `bool` | Whether the parts report the sensors that they enter, or the visitors of a sensor. |

#### The struct `Simulation2D.MotionLocks` of physics2d

The motions that a body never makes.

| Field | Type | Description |
| --- | --- | --- |
| `x` | `bool` | Whether the body never moves along `x`. |
| `y` | `bool` | Whether the body never moves along `y`. |
| `rotation` | `bool` | Whether the body never turns. |

#### The struct `Simulation2D.MassData` of physics2d

The mass of a body.

| Field | Type | Description |
| --- | --- | --- |
| `mass` | `f32` | The mass in kilograms. |
| `center` | `vec2` | The center of mass in the space of the body. |
| `inertia` | `f32` | The rotational inertia around the center of mass. |

#### The struct `Simulation2D.Material` of physics2d

The material of the parts of a body.

| Field | Type | Description |
| --- | --- | --- |
| `density` | `f32` | The mass of each square meter. |
| `friction` | `f32` | The friction. |
| `restitution` | `f32` | The bounce. |
| `rollingResistance` | `f32` | How much the parts resist rolling. |
| `tangentSpeed` | `f32` | The speed of a conveyor along the surface. |
| `oneWay` | `vec2` | The direction that a one-way platform lets bodies pass along, or a zero vector for a solid surface. |

#### The struct `Simulation2D.Filter` of physics2d

Which parts touch each other.

| Field | Type | Description |
| --- | --- | --- |
| `category` | `u32` | The categories of the parts. |
| `mask` | `u32` | The categories that the parts touch. |
| `group` | `i32` | The group, whose parts always touch each other when positive and never when negative. |

#### The struct `Simulation2D.BodyOptions` of physics2d

A new body, whose chain carries the structs that a backend of a plugin reads while it makes the body, such as the material of a solver of its own, which a backend that does not know a struct marked as required refuses with `unsupported`.

| Field | Type | Description |
| --- | --- | --- |
| `type` | `enum<BodyType>` | How the body moves. |
| `shape` | `handle<Shape>` | The shape of the body in `Shapes2D`, or 0 for a body without parts. |
| `material` | `struct<Material>` | The material of every part. |
| `filter` | `struct<Filter>` | The filter of every part. |
| `sensor` | `bool` | Whether the parts are sensors. |
| `events` | `struct<Events>` | The events of the parts. |
| `position` | `vec2` | The origin of the body. |
| `rotation` | `f32` | The turn of the body. |
| `linearVelocity` | `vec2` | The starting velocity. |
| `angularVelocity` | `f32` | The starting turn each second. |
| `linearDamping` | `f32` | How fast the motion fades. |
| `angularDamping` | `f32` | How fast the turn fades. |
| `gravityScale` | `f32` | The share of the gravity that the body feels. |
| `locks` | `struct<MotionLocks>` | The motions that the body never makes. |
| `bullet` | `bool` | Whether the body sweeps against dynamic bodies too. |
| `continuousThreshold` | `f32` | The share of its size that the body moves in one step before it sweeps. |
| `fastRotation` | `bool` | Whether the body turns faster than the solver usually allows, such as a wheel. |
| `sleepEnabled` | `bool` | Whether the body may fall asleep. |
| `sleepVelocity` | `f32` | The speed below which the body falls asleep, or a negative speed for the one that the backend chooses. |

#### The struct `Simulation2D.BodyShape` of physics2d

The shape of a body with the material, filter, sensor flag and events that every part shares unless a child of a compound gives its own.

| Field | Type | Description |
| --- | --- | --- |
| `shape` | `handle<Shape>` | The shape in `Shapes2D`, or 0 for none. |
| `material` | `struct<Material>` | The material of every part. |
| `filter` | `struct<Filter>` | The filter of every part. |
| `sensor` | `bool` | Whether the parts are sensors. |
| `events` | `struct<Events>` | The events of the parts. |

#### The struct `Simulation2D.Push` of physics2d

A force or an impulse on a body.

| Field | Type | Description |
| --- | --- | --- |
| `kind` | `enum<PushKind>` | Whether the push is a force or an impulse. |
| `value` | `vec2` | The force or the impulse. |
| `point` | `vec2` | The point in the world that the push acts at, which `atPoint` turns on. |
| `atPoint` | `bool` | Whether the push acts at the point instead of the center of mass. |
| `wake` | `bool` | Whether the push wakes the body, since a push that does not wake acts only on an awake body. |

#### The struct `Simulation2D.Turn` of physics2d

A torque or an angular impulse on a body.

| Field | Type | Description |
| --- | --- | --- |
| `kind` | `enum<PushKind>` | Whether the turn is a torque or an angular impulse. |
| `value` | `f32` | The torque or the angular impulse. |
| `wake` | `bool` | Whether the turn wakes the body. |

#### The struct `Simulation2D.Wind` of physics2d

The air that passes a part.

| Field | Type | Description |
| --- | --- | --- |
| `wind` | `vec2` | The velocity of the air. |
| `drag` | `f32` | How strongly the air pushes along itself. |
| `lift` | `f32` | How strongly the air pushes across itself. |
| `wake` | `bool` | Whether the push wakes the body. |

#### The struct `Simulation2D.Load` of physics2d

The load that a joint holds.

| Field | Type | Description |
| --- | --- | --- |
| `force` | `f32` | The force. |
| `torque` | `f32` | The torque. |

#### The struct `Simulation2D.Break` of physics2d

A joint that the last step destroyed because its load passed its break limits.

| Field | Type | Description |
| --- | --- | --- |
| `joint` | `handle<Joint>` | The joint, which is gone. |
| `first` | `handle<Body>` | The first body of the joint. |
| `second` | `handle<Body>` | The second body of the joint, or 0 for a joint to the world. |
| `load` | `struct<Load>` | The load at the end of the step. |

#### The struct `Simulation2D.Move` of physics2d

A body that the last step moved.

| Field | Type | Description |
| --- | --- | --- |
| `body` | `handle<Body>` | The body. |
| `transform` | `struct<Transform>` | The transform it ended at. |

#### The struct `Simulation2D.BodyEntry` of physics2d

One body of a list.

| Field | Type | Description |
| --- | --- | --- |
| `body` | `handle<Body>` | The body. |

#### The struct `Simulation2D.JointEntry` of physics2d

One joint of a list.

| Field | Type | Description |
| --- | --- | --- |
| `joint` | `handle<Joint>` | The joint. |

#### The struct `Simulation2D.JointBodies` of physics2d

The bodies of a joint.

| Field | Type | Description |
| --- | --- | --- |
| `first` | `handle<Body>` | The first body. |
| `second` | `handle<Body>` | The second body, or 0 for a joint to the world. |

#### The struct `Simulation2D.Outline` of physics2d

One outline of the parts of a body, in the world.

| Field | Type | Description |
| --- | --- | --- |
| `points` | `list<vec2>` | The points of the outline. |
| `closed` | `bool` | Whether the outline joins its last point to its first. |

#### The struct `Simulation2D.Part` of physics2d

A part of a body: the center of a circle, the two centers of a capsule, the ends of a segment or of a segment of a chain, or the corners of a convex polygon with the normals of its sides, and its radius, which rounds the corners of a polygon too. The bounds are always in the world.

| Field | Type | Description |
| --- | --- | --- |
| `id` | `handle<Part>` | The part. |
| `body` | `handle<Body>` | The body of the part. |
| `kind` | `enum<PartKind>` | The kind of the part. |
| `points` | `list<vec2>` | The points of the part. |
| `normals` | `list<vec2>` | The normals of the sides of a polygon, one for each point. |
| `radius` | `f32` | The radius. |
| `child` | `i32` | The child of the compound of the body that made the part, or -1. |
| `filter` | `struct<Filter>` | The filter of the part. |
| `sensor` | `bool` | Whether the part is a sensor. |
| `bounds` | `rect` | The bounds of the part in the world. |

#### The struct `Simulation2D.ClosestPoint` of physics2d

The point of the solid parts of a body closest to a point.

| Field | Type | Description |
| --- | --- | --- |
| `found` | `bool` | Whether the body has solid parts. |
| `point` | `vec2` | The closest point, which is the point itself inside a part. |

#### The struct `Simulation2D.Spring` of physics2d

A soft spring.

| Field | Type | Description |
| --- | --- | --- |
| `frequency` | `f32` | The stiffness in hertz, 0 for a rigid joint. |
| `damping` | `f32` | The damping ratio. |

#### The struct `Simulation2D.Motor` of physics2d

The motor of a joint.

| Field | Type | Description |
| --- | --- | --- |
| `state` | `enum<MotorState>` | What the motor drives. |
| `targetVelocity` | `f32` | The velocity that the motor drives. |
| `targetPosition` | `f32` | The position that the motor drives. |
| `maxForce` | `f32` | The most force of the motor. |
| `maxTorque` | `f32` | The most torque of the motor. |
| `spring` | `struct<Spring>` | The spring that drives a position. |

#### The struct `Simulation2D.JointOptions` of physics2d

A new joint between two bodies, or between a body and the world, whose chain carries the structs that a backend of a plugin reads while it makes the joint.

| Field | Type | Description |
| --- | --- | --- |
| `type` | `enum<JointType>` | What the joint keeps. |
| `first` | `handle<Body>` | The first body. |
| `second` | `handle<Body>` | The second body, or 0 for a joint to the world. |
| `point` | `vec2` | The point of the joint on the first body, in the world. |
| `secondPoint` | `vec2` | The point of the joint on the second body, which `hasSecondPoint` turns on. |
| `hasSecondPoint` | `bool` | Whether the joint has a point of its own on the second body. |
| `axis` | `vec2` | The axis of a slider or a wheel. |
| `lower` | `f32` | The lower limit, or negative infinity for none. |
| `upper` | `f32` | The upper limit, or infinity for none. |
| `motor` | `struct<Motor>` | The motor. |
| `spring` | `struct<Spring>` | The spring. |
| `restLength` | `f32` | The length that a distance joint keeps. |
| `collideConnected` | `bool` | Whether the bodies of the joint touch each other. |
| `breakForce` | `f32` | The force that breaks the joint, or infinity for none. |
| `breakTorque` | `f32` | The torque that breaks the joint, or infinity for none. |

#### The struct `Simulation2D.CharacterOptions` of physics2d

The capsule of a new character around its kinematic body, which the character checked.

| Field | Type | Description |
| --- | --- | --- |
| `position` | `vec2` | Where the character stands. |
| `radius` | `f32` | The radius of the capsule. |
| `height` | `f32` | The height of the capsule. |
| `maxSlopeAngle` | `f32` | The steepest ground in radians that the character stands on. |
| `stepHeight` | `f32` | The highest step that the character walks up. |
| `floorDistance` | `f32` | How far below the feet the character finds the ground. |
| `strength` | `f32` | The force that the character pushes dynamic bodies with. |
| `filter` | `struct<Filter>` | The filter of the capsule. |

#### The struct `Simulation2D.Ray` of physics2d

A ray of a cast.

| Field | Type | Description |
| --- | --- | --- |
| `origin` | `vec2` | Where the ray starts. |
| `direction` | `vec2` | The direction of the ray, of length 1. |
| `length` | `f32` | How far the ray reaches, which is finite and positive. |

#### The struct `Simulation2D.QueryFilter` of physics2d

The filter of a query.

| Field | Type | Description |
| --- | --- | --- |
| `mask` | `u32` | The categories that the query finds. |
| `sensors` | `bool` | Whether the query finds sensors. |
| `ignored` | `list<handle<Body>>` | The bodies that the query ignores. |

#### The struct `Simulation2D.Hit` of physics2d

A hit of a cast and how far along the cast it lies.

| Field | Type | Description |
| --- | --- | --- |
| `found` | `bool` | Whether the cast hit something. |
| `body` | `handle<Body>` | The body that the cast hit. |
| `child` | `i32` | The child of the compound that the cast hit, or -1. |
| `point` | `vec2` | The point of the hit. |
| `normal` | `vec2` | The normal of the surface at the hit. |
| `distance` | `f32` | How far along the cast the hit lies. |

#### The struct `Simulation2D.ShapeCast` of physics2d

A shape that moves from where it starts.

| Field | Type | Description |
| --- | --- | --- |
| `shape` | `handle<Shape>` | The shape in `Shapes2D`. |
| `start` | `struct<Transform>` | Where the shape starts. |
| `motion` | `vec2` | How far the shape moves. |

#### The struct `Simulation2D.Circle` of physics2d

A circle of a query.

| Field | Type | Description |
| --- | --- | --- |
| `center` | `vec2` | The center. |
| `radius` | `f32` | The radius. |

#### The struct `Simulation2D.Search` of physics2d

A search for the bodies near a point, as the senses look.

| Field | Type | Description |
| --- | --- | --- |
| `center` | `vec2` | The point. |
| `reach` | `f32` | How far from the point the bounds of a part reach. |
| `mask` | `u32` | The categories that the search finds. |
| `searcher` | `handle<Body>` | The body that searches, which the search skips. |

#### The struct `Simulation2D.Nearby` of physics2d

A body near a point that a search found.

| Field | Type | Description |
| --- | --- | --- |
| `body` | `handle<Body>` | The body. |
| `point` | `vec2` | The middle of its bounds. |
| `category` | `u32` | The category of its part that the search found. |

#### The struct `Simulation2D.Line` of physics2d

A line of sight between two points.

| Field | Type | Description |
| --- | --- | --- |
| `from` | `vec2` | Where the line starts. |
| `to` | `vec2` | Where the line ends. |
| `mask` | `u32` | The categories that block the line. |
| `skipped` | `handle<Body>` | A body that never blocks the line, or 0. |
| `alsoSkipped` | `handle<Body>` | Another body that never blocks the line, or 0. |

### `haylen.physics2d.Backend2D`

An interface. A physics engine that simulates 2D worlds, such as the built-in `box2d` or the solver of a plugin, which `Backends2D` holds by name. The C++ layer calls it through `physics2d::Backend2DClient` and implements it through `physics2d::Backend2DProvider`.

In Lua: A backend simulates on the threads of the steps and the queries of its worlds, where Lua never runs, and scripts choose one by name with the `backend` option of `physics2d.world` and the key `physics2d.backend` of `haylen.json`.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `getName()` | `string` | `any` | None | Returns the name that the app chooses the backend by, which stays the same while the backend lives. |
| `createSimulation(options: struct<Simulation2D.Settings>)` | `object<Simulation2D>` | `frame` | `invalid`, `unsupported`, `failed` | Makes the simulation of a new world with settings that the world checked, which steps on the jobs of the engine with the threads of the settings, or on the thread that steps it alone with one thread. |

### `haylen.physics2d.StepHook2D`

An interface. A function that runs at one phase of every step of a world, such as a plugin that pushes the bodies of a world before it advances or reads where they went after it. The C++ layer calls it through `physics2d::StepHook2DClient` and implements it through `physics2d::StepHook2DProvider`.

In Lua: Scripts add the hooks of a world with `world:addStepHook` of `haylen.physics2d`, which takes a function.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `run(world: handle<World>, deltaSeconds: f32)` | Nothing | `frame` | `failed` | Runs at the phase of the step. |

### `haylen.physics2d.WorldHelper2D`

An interface. A part of a plugin that acts on a world in its steps and keeps a state of its own besides the bodies and joints of the world, which the world joins to its saved state, its layout and its state hash, so a restore brings the helper back with the bodies and the steps after it run as they ran after the save. The C++ layer calls it through `physics2d::WorldHelper2DClient` and implements it through `physics2d::WorldHelper2DProvider`.

In Lua: The state of a helper joins the saved states and the hashes of a world, which scripts read through `world:stateHash` and the snapshots of `haylen.snapshots`.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `saveState(bytes: sink<StatePiece2D>)` | Nothing | `frame` | None | Writes the state of the helper into the sink. |
| `restoreState(state: bytes)` | `u64` | `frame` | `invalid` | Takes back what `saveState` wrote from the front of the bytes and returns how many it read, failing with `invalid` for bytes that end first. |
| `hashLayout(hash: u64)` | `u64` | `frame` | None | Mixes what a state needs to match before it restores, such as the kind of the helper, into a 64-bit FNV-1a hash and returns it. |
| `hashState(hash: u64)` | `u64` | `frame` | None | Mixes the state bit for bit into a 64-bit FNV-1a hash and returns it. |

### `haylen.physics2d.Backends2D`

A registry service. The backends that simulate the 2D worlds of an app, by name, with the built-in `box2d` among them. The key `physics2d.backend` of `haylen.json` chooses the backend of new worlds, which is the first one added without it, and a backend that leaves destroys the worlds that it simulates. The C++ layer calls it through `physics2d::Backends2DClient` and implements it through `physics2d::Backends2DProvider`.

In Lua: Backends simulate on the threads of the steps of their worlds, where Lua never runs, and scripts list them with `physics2d.backends` and choose one with the `backend` option of `physics2d.world`.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `add(backend: object<Backend2D>, owner: owner)` | `handle<Backend>` | `frame` | `invalid`, `stale` | Adds a backend under the owner, failing with `invalid` for a name that another backend holds. |
| `remove(backend: handle<Backend>)` | Nothing | `frame` | `stale` | Removes a backend and destroys the worlds that it simulates. |
| `find(name: string)` | `object<Backend2D>` | `frame` | `notFound` | Returns the backend of a name, such as the built-in `box2d` that a backend of a plugin wraps, which stays valid while the backend is added. |

### `haylen.physics2d.Shapes2D`

A singleton service. The collision shapes of the bodies of 2D worlds as handles, which a backend of a plugin reads the geometry of. A shape never changes, and its handle stays valid while a body or a query that handed it out holds it. The C++ layer calls it through `physics2d::Shapes2DClient` and implements it through `physics2d::Shapes2DProvider`.

In Lua: Backends read shapes on the threads of the steps and queries of their worlds, where Lua never runs, and scripts make shapes with the shape options of `haylen.physics2d`.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `getShape(shape: handle<Shape>)` | `struct<Shape>` | `any` | `stale` | Returns the geometry of a shape. |
| `readPoints(shape: handle<Shape>, points: sink<Point>)` | Nothing | `any` | `stale` | Writes the points of a polygon or a chain into the sink. |
| `readPiece(shape: handle<Shape>, piece: u32, points: sink<Point>)` | Nothing | `any` | `stale`, `invalid` | Writes the corners of one convex piece of a polygon into the sink, at most 8 of them. |
| `getChild(shape: handle<Shape>, index: u32)` | `struct<Child>` | `any` | `stale`, `invalid` | Returns a child of a compound. |

#### The enum `Shapes2D.ShapeKind` of physics2d

The kind of a shape.

| Value | Description |
| --- | --- |
| `circle` | A circle of a radius around the origin. |
| `box` | A box of a size around the origin. |
| `capsule` | A capsule of a radius between two points. |
| `segment` | A segment between two points. |
| `polygon` | A polygon of points, which the engine split into convex pieces. |
| `chain` | A chain of segments through points, open or closed. |
| `compound` | A shape of children, each a shape with its own place. |

#### The enum `Shapes2D.ChildSensor` of physics2d

Whether the parts of a child of a compound are sensors.

| Value | Description |
| --- | --- |
| `inherit` | As the body says. |
| `solid` | Solid parts. |
| `sensor` | Sensors. |

#### The struct `Shapes2D.Shape` of physics2d

The geometry of a shape, of which its kind reads the fields that it has.

| Field | Type | Description |
| --- | --- | --- |
| `kind` | `enum<ShapeKind>` | The kind. |
| `radius` | `f32` | The radius of a circle or a capsule. |
| `size` | `vec2` | The size of a box. |
| `first` | `vec2` | The first point of a capsule or a segment. |
| `second` | `vec2` | The second point of a capsule or a segment. |
| `loop` | `bool` | Whether a chain joins its last point to its first. |
| `points` | `u32` | The points of a polygon or a chain, which `readPoints` writes. |
| `pieces` | `u32` | The convex pieces of a polygon, which `readPiece` writes. |
| `children` | `u32` | The children of a compound, which `getChild` returns. |

#### The struct `Shapes2D.Point` of physics2d

One point of a shape.

| Field | Type | Description |
| --- | --- | --- |
| `value` | `vec2` | The point in the space of the shape. |

#### The struct `Shapes2D.Child` of physics2d

A child of a compound.

| Field | Type | Description |
| --- | --- | --- |
| `shape` | `handle<Shape>` | The shape of the child, which stays valid while the compound does. |
| `position` | `vec2` | The place of the child in the compound. |
| `rotation` | `f32` | The turn of the child in the compound. |
| `material` | `struct<Simulation2D.Material>` | The material of the child, which `ownMaterial` turns on. |
| `ownMaterial` | `bool` | Whether the child has a material of its own instead of the one of the body. |
| `filter` | `struct<Simulation2D.Filter>` | The filter of the child, which `ownFilter` turns on. |
| `ownFilter` | `bool` | Whether the child has a filter of its own instead of the one of the body. |
| `sensor` | `enum<ChildSensor>` | Whether the parts of the child are sensors. |

### `haylen.physics2d.Worlds2D`

A singleton service. The 2D physics worlds that the plugin made for the worlds of nodes, as handles, with the step hooks and helpers that plugins add to them. The C++ layer calls it through `physics2d::Worlds2DClient` and implements it through `physics2d::Worlds2DProvider`.

In Lua: Scripts reach the worlds through `physics2d.world`, add their hooks with `world:addStepHook` and keep their states through `haylen.snapshots`.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `listWorlds(worlds: sink<World>)` | Nothing | `frame` | None | Writes the worlds that live into the sink. |
| `addStepHook(world: handle<World>, phase: enum<StepPhase>, hook: object<StepHook2D>, owner: owner)` | `handle<StepHook>` | `frame` | `stale` | Adds a hook that runs at a phase of every step of a world until it is removed, its owner ends or the world ends. |
| `removeStepHook(hook: handle<StepHook>)` | Nothing | `frame` | `stale` | Removes a hook. |
| `addHelper(world: handle<World>, helper: object<WorldHelper2D>, owner: owner)` | `handle<Helper>` | `frame` | `stale` | Adds a helper whose state joins the saved states, the layout and the state hash of a world until it is removed, its owner ends or the world ends. |
| `removeHelper(helper: handle<Helper>)` | Nothing | `frame` | `stale` | Removes a helper. |

#### The enum `Worlds2D.StepPhase` of physics2d

When a hook runs in a step.

| Value | Description |
| --- | --- |
| `before` | Before the simulation advances, where forces apply. |
| `after` | After the simulation advanced, where the new positions are known. |

#### The struct `Worlds2D.World` of physics2d

A world that lives.

| Field | Type | Description |
| --- | --- | --- |
| `world` | `handle<World>` | The world. |
| `backend` | `string` | The name of the backend that simulates it. |

## The context physics3d

The 3D physics of the engine, which the built-in plugin `haylen.physics3d` provides: the backends that simulate the worlds of an app and make their shapes, which plugins add and the app chooses by name, the simulation of one world with its bodies, joints and soft bodies as handles, the motions of its characters and vehicles, and the step hooks that plugins add to the worlds.

The Lua modules that bind the context through its clients, whose names follow the verbs of the Lua API: `haylen.physics3d`.

#### The struct `StatePiece3D` of physics3d

A piece of a saved state.

| Field | Type | Description |
| --- | --- | --- |
| `data` | `bytes` | The bytes, which the receiver appends to the state. |

#### The struct `BodyTransform3D` of physics3d

The position and the rotation of a body, a character, a wheel or a shape that a query places.

| Field | Type | Description |
| --- | --- | --- |
| `position` | `vec3` | The position, in meters. |
| `rotation` | `quat` | The rotation. |

#### The struct `ShapeChild3D` of physics3d

A child of a compound where it stands in the compound.

| Field | Type | Description |
| --- | --- | --- |
| `shape` | `object<Shape3D>` | The shape of the child. |
| `position` | `vec3` | The position, in meters. |
| `rotation` | `quat` | The rotation. |

### `haylen.physics3d.Shape3D`

An interface. A collision shape that a backend made for the bodies of its worlds, which many bodies share and which belongs to no world. The C++ layer calls it through `physics3d::Shape3DClient` and implements it through `physics3d::Shape3DProvider`.

In Lua: Backends make shapes on any thread, where Lua never runs, and scripts make shapes through the functions of `haylen.physics3d`.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `getFacts()` | `struct<Facts>` | `any` | None | Returns what the shape weighs and where it lies. |
| `readTriangles(corners: sink<Corner>)` | Nothing | `any` | None | Writes the corners of the triangles that draw the shape into the sink, three for each triangle. |
| `release()` | Nothing | `any` | None | Lets go of the shape, which every holder that received it calls once. |

#### The struct `Shape3D.Facts` of physics3d

What a shape weighs and where it lies, at the density it was made with.

| Field | Type | Description |
| --- | --- | --- |
| `bounds` | `box3d` | The box that holds the shape where it stands, in meters. |
| `centerOfMass` | `vec3` | The center of mass, in meters. |
| `volume` | `f32` | The volume, in cubic meters. |
| `mass` | `f32` | The mass, in kilograms. |
| `solid` | `bool` | Whether the shape encloses a volume, which a dynamic body and a query need. |

#### The struct `Shape3D.Corner` of physics3d

A corner of a triangle.

| Field | Type | Description |
| --- | --- | --- |
| `point` | `vec3` | The corner, in meters. |

### `haylen.physics3d.SoftBodyShape3D`

An interface. A template of soft bodies that a backend made, which many soft bodies share and which belongs to no world. The C++ layer calls it through `physics3d::SoftBodyShape3DClient` and implements it through `physics3d::SoftBodyShape3DProvider`.

In Lua: Backends make shapes on any thread, where Lua never runs, and scripts make shapes through the functions of `haylen.physics3d`.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `release()` | Nothing | `any` | None | Lets go of the template, which every holder that received it calls once. |

### `haylen.physics3d.ContactFilter3D`

An interface. Takes part in the contacts of a simulation on the threads of its step, many at once, as the contact listeners of a world do: it tells whether two bodies whose filters collide may touch and changes the material of a contact that begins or continues. The C++ layer calls it through `physics3d::ContactFilter3DClient` and implements it through `physics3d::ContactFilter3DProvider`.

In Lua: A simulation asks its filter on the threads of its step, where Lua never runs, and scripts refuse contacts through the groups and masks of `haylen.physics3d`.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `validate(first: handle<Body>, second: handle<Body>)` | `bool` | `any` | None | Tells whether two bodies may touch in this step. |
| `adjust(contact: struct<Contact>, material: struct<ContactMaterial>)` | `struct<ContactMaterial>` | `any` | `unsupported` | Returns the material of a contact that begins or continues, which starts as the bodies combine their own. |

#### The enum `ContactFilter3D.ContactKind` of physics3d

What happened to a contact or a body in a step.

| Value | Description |
| --- | --- |
| `contactBegin` | Two bodies began to touch. |
| `contactPersist` | Two bodies still touch. |
| `contactEnd` | Two bodies stopped touching. |
| `hit` | Two bodies hit each other faster than the threshold of hits. |
| `sensorBegin` | A body entered a sensor, which comes first. |
| `sensorEnd` | A body left a sensor, which comes first. |
| `wake` | A body woke. |
| `sleep` | A body fell asleep. |

#### The struct `ContactFilter3D.ContactPoint` of physics3d

A point where two bodies touch.

| Field | Type | Description |
| --- | --- | --- |
| `point` | `vec3` | The point in the world. |
| `separation` | `f32` | How far the bodies are apart at the point, negative where they overlap. |
| `normalImpulse` | `f32` | The impulse that pushes the bodies apart. |

#### The struct `ContactFilter3D.Contact` of physics3d

A contact of two bodies, or an event of one body that names it first.

| Field | Type | Description |
| --- | --- | --- |
| `kind` | `enum<ContactKind>` | What happened. |
| `first` | `handle<Body>` | The first body. |
| `second` | `handle<Body>` | The second body. |
| `normal` | `vec3` | The direction from the first body to the second. |
| `speed` | `f32` | The speed of the approach. |
| `tangentImpulse` | `f32` | The impulse of the friction. |
| `points` | `list<struct<ContactPoint>>` | The points where the bodies touch. |

#### The struct `ContactFilter3D.ContactMaterial` of physics3d

The friction and restitution of one contact.

| Field | Type | Description |
| --- | --- | --- |
| `friction` | `f32` | The friction. |
| `restitution` | `f32` | The bounce. |

### `haylen.physics3d.CharacterMotion3D`

An interface. The motion of a character that a simulation made, which walks on the bodies of its world by its own rules. The C++ layer calls it through `physics3d::CharacterMotion3DClient` and implements it through `physics3d::CharacterMotion3DProvider`.

In Lua: The world moves characters and vehicles on the thread that steps it, and scripts reach them through `haylen.physics3d`.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `move(motion: struct<Move>)` | `vec3` | `any` | `unsupported` | Moves the character by its velocity and the gravity over the time and returns the velocity it kept. |
| `refreshGround()` | Nothing | `any` | None | Finds the ground under the character again where it stands. |
| `getTransform()` | `struct<BodyTransform3D>` | `any` | None | Returns where the character stands. |
| `setTransform(value: struct<BodyTransform3D>)` | Nothing | `any` | `unsupported` | Moves the character at once. |
| `getGround()` | `struct<Ground>` | `any` | None | Returns the ground under the character. |
| `setShape(shape: object<Shape3D>)` | `bool` | `any` | `invalid` | Gives the character another shape of its backend when it fits where the character stands, and tells whether it fit. |
| `configure(options: struct<Options>)` | Nothing | `any` | `unsupported` | Takes options that the character checked, keeping its shape and its place. |
| `getBodyId()` | `handle<Body>` | `any` | None | Returns the body that the character carries, or 0 without one. |
| `release()` | Nothing | `any` | None | Ends the motion, which the character calls once. |

#### The enum `CharacterMotion3D.GroundState` of physics3d

Where a character stands.

| Value | Description |
| --- | --- |
| `onGround` | On ground it can walk on. |
| `onSteepGround` | On ground too steep to walk on. |
| `notSupported` | Touching ground that does not hold it. |
| `inAir` | In the air. |

#### The struct `CharacterMotion3D.Move` of physics3d

The motion of one step.

| Field | Type | Description |
| --- | --- | --- |
| `velocity` | `vec3` | The velocity it wants. |
| `gravity` | `vec3` | The gravity. |
| `deltaSeconds` | `f32` | The time. |

#### The struct `CharacterMotion3D.Ground` of physics3d

The ground under a character.

| Field | Type | Description |
| --- | --- | --- |
| `state` | `enum<GroundState>` | Where it stands. |
| `position` | `vec3` | The point of the ground. |
| `normal` | `vec3` | The normal of the ground. |
| `velocity` | `vec3` | The velocity of the ground. |
| `body` | `handle<Body>` | The body of the ground, or 0. |

#### The struct `CharacterMotion3D.Options` of physics3d

A new character.

| Field | Type | Description |
| --- | --- | --- |
| `shape` | `object<Shape3D>` | The shape. |
| `position` | `vec3` | The position. |
| `rotation` | `quat` | The rotation. |
| `up` | `vec3` | The up direction. |
| `maxSlopeAngle` | `f32` | The steepest slope it walks on, in radians. |
| `stepHeight` | `f32` | The highest step it climbs. |
| `floorDistance` | `f32` | How far down it sticks to the floor. |
| `mass` | `f32` | The mass. |
| `strength` | `f32` | The force it pushes with. |
| `padding` | `f32` | The gap it keeps. |
| `recoverySpeed` | `f32` | How fast it leaves an overlap. |
| `predictiveDistance` | `f32` | How far ahead it looks for contacts. |
| `gravity` | `bool` | Whether gravity pulls it. |
| `category` | `u32` | Its categories. |
| `mask` | `u32` | The categories it collides with. |
| `innerBody` | `bool` | Whether it carries a body that other bodies and queries meet. |
| `innerShape` | `object<Shape3D>` | The shape of that body, or the shape of the character without one. |
| `enabled` | `bool` | Whether it takes part in the simulation. |

### `haylen.physics3d.RigidCharacterMotion3D`

An interface. The motion of a rigid character that a simulation made, a dynamic body with its rotation locked. The C++ layer calls it through `physics3d::RigidCharacterMotion3DClient` and implements it through `physics3d::RigidCharacterMotion3DProvider`.

In Lua: The world moves characters and vehicles on the thread that steps it, and scripts reach them through `haylen.physics3d`.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `findGround()` | Nothing | `any` | None | Finds the ground under the character. |
| `getVelocity()` | `vec3` | `any` | None | Returns the velocity. |
| `setVelocity(value: vec3)` | Nothing | `any` | None | Sets the velocity. |
| `getTransform()` | `struct<BodyTransform3D>` | `any` | None | Returns where the character stands. |
| `setTransform(value: struct<BodyTransform3D>)` | Nothing | `any` | `unsupported` | Moves the character at once. |
| `getGround()` | `struct<CharacterMotion3D.Ground>` | `any` | None | Returns the ground under the character. |
| `setShape(shape: object<Shape3D>)` | `bool` | `any` | `invalid` | Gives the character another shape of its backend when it fits, and tells whether it fit. |
| `configure(options: struct<Options>)` | Nothing | `any` | `unsupported` | Takes options that the character checked. |
| `getBodyId()` | `handle<Body>` | `any` | None | Returns the body that the character carries, or 0 without one. |
| `release()` | Nothing | `any` | None | Ends the motion, which the character calls once. |

#### The struct `RigidCharacterMotion3D.Options` of physics3d

A new rigid character.

| Field | Type | Description |
| --- | --- | --- |
| `shape` | `object<Shape3D>` | The shape. |
| `position` | `vec3` | The position. |
| `rotation` | `quat` | The rotation. |
| `up` | `vec3` | The up direction. |
| `maxSlopeAngle` | `f32` | The steepest slope it stands on. |
| `mass` | `f32` | The mass. |
| `friction` | `f32` | The friction. |
| `gravityScale` | `f32` | The share of the gravity. |
| `category` | `u32` | Its categories. |
| `mask` | `u32` | The categories it collides with. |

### `haylen.physics3d.WheeledVehicleMotion3D`

An interface. The motion of a wheeled vehicle that a simulation made on its chassis. The C++ layer calls it through `physics3d::WheeledVehicleMotion3DClient` and implements it through `physics3d::WheeledVehicleMotion3DProvider`.

In Lua: The world moves characters and vehicles on the thread that steps it, and scripts reach them through `haylen.physics3d`.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `setInput(value: struct<Input>)` | Nothing | `any` | `unsupported` | Takes what the driver does. |
| `getEngineRPM()` | `f32` | `any` | None | Returns the turns of the engine each minute. |
| `getGear()` | `i32` | `any` | None | Returns the gear, negative for the gears backward and 0 for neutral. |
| `setGear(value: i32)` | Nothing | `any` | None | Shifts to a gear of a manual gearbox. |
| `getWheel(index: u64)` | `struct<WheelState>` | `any` | None | Returns the state of a wheel. |
| `release()` | Nothing | `any` | None | Ends the motion, which the vehicle calls once. |

#### The enum `WheeledVehicleMotion3D.GearboxMode` of physics3d

How a gearbox shifts.

| Value | Description |
| --- | --- |
| `automatic` | By itself. |
| `manual` | When the app shifts. |

#### The struct `WheeledVehicleMotion3D.Input` of physics3d

What the driver of a wheeled vehicle does.

| Field | Type | Description |
| --- | --- | --- |
| `forward` | `f32` | The throttle, negative backward. |
| `right` | `f32` | The steer, negative to the left. |
| `brake` | `f32` | The brake. |
| `handBrake` | `f32` | The hand brake. |

#### The struct `WheeledVehicleMotion3D.WheelState` of physics3d

Where a wheel of a vehicle stands and what it touches.

| Field | Type | Description |
| --- | --- | --- |
| `transform` | `struct<BodyTransform3D>` | The transform of the wheel. |
| `contact` | `bool` | Whether it touches the ground. |
| `ground` | `handle<Body>` | The body it touches, or 0. |
| `contactPoint` | `vec3` | The point it touches. |
| `contactNormal` | `vec3` | The normal there. |
| `suspensionLength` | `f32` | The length of the suspension. |
| `angularVelocity` | `f32` | The angular velocity. |
| `steerAngle` | `f32` | The steer. |
| `longitudinalSlip` | `f32` | The slip along the wheel. |
| `lateralSlip` | `f32` | The slip across the wheel. |

#### The struct `WheeledVehicleMotion3D.VehicleEngine` of physics3d

The engine of a vehicle.

| Field | Type | Description |
| --- | --- | --- |
| `maxTorque` | `f32` | The largest torque. |
| `minRPM` | `f32` | The lowest turns each minute. |
| `maxRPM` | `f32` | The highest turns each minute. |
| `inertia` | `f32` | The inertia. |
| `angularDamping` | `f32` | The damping. |

#### The struct `WheeledVehicleMotion3D.Gearbox` of physics3d

The gearbox of a vehicle.

| Field | Type | Description |
| --- | --- | --- |
| `mode` | `enum<GearboxMode>` | How it shifts. |
| `gearRatios` | `list<f32>` | The ratios of the gears forward. |
| `reverseGearRatios` | `list<f32>` | The ratios of the gears backward. |
| `switchTime` | `f32` | The seconds of a shift. |
| `clutchReleaseTime` | `f32` | The seconds the clutch takes. |
| `switchLatency` | `f32` | The seconds between shifts. |
| `shiftUpRPM` | `f32` | The turns each minute that shift up. |
| `shiftDownRPM` | `f32` | The turns each minute that shift down. |
| `clutchStrength` | `f32` | The strength of the clutch. |

#### The struct `WheeledVehicleMotion3D.Wheel` of physics3d

A wheel of a wheeled vehicle.

| Field | Type | Description |
| --- | --- | --- |
| `position` | `vec3` | The position on the chassis. |
| `suspensionDirection` | `vec3` | The direction of the suspension. |
| `steeringAxis` | `vec3` | The axis it steers around. |
| `up` | `vec3` | The up direction. |
| `forward` | `vec3` | The forward direction. |
| `suspensionMinLength` | `f32` | The shortest suspension. |
| `suspensionMaxLength` | `f32` | The longest suspension. |
| `suspensionFrequency` | `f32` | The frequency of the suspension. |
| `suspensionDamping` | `f32` | The damping of the suspension. |
| `radius` | `f32` | The radius. |
| `width` | `f32` | The width. |
| `maxSteerAngle` | `f32` | The largest steer. |
| `maxBrakeTorque` | `f32` | The largest torque of the brake. |
| `maxHandBrakeTorque` | `f32` | The largest torque of the hand brake. |
| `longitudinalFriction` | `list<vec2>` | The friction along the wheel by its slip. |
| `lateralFriction` | `list<vec2>` | The friction across the wheel by its slip angle. |

#### The struct `WheeledVehicleMotion3D.Differential` of physics3d

A differential of a wheeled vehicle.

| Field | Type | Description |
| --- | --- | --- |
| `leftWheel` | `i32` | The left wheel, or -1. |
| `rightWheel` | `i32` | The right wheel, or -1. |
| `ratio` | `f32` | The ratio. |
| `leftRightSplit` | `f32` | The share of the left wheel. |
| `limitedSlipRatio` | `f32` | The limit of the slip between the wheels. |
| `engineTorqueRatio` | `f32` | The share of the torque of the engine. |

#### The struct `WheeledVehicleMotion3D.AntiRollBar` of physics3d

A bar that keeps a wheeled vehicle from rolling.

| Field | Type | Description |
| --- | --- | --- |
| `leftWheel` | `u32` | The left wheel. |
| `rightWheel` | `u32` | The right wheel. |
| `stiffness` | `f32` | The stiffness. |

#### The struct `WheeledVehicleMotion3D.Lean` of physics3d

How a vehicle of two wheels leans.

| Field | Type | Description |
| --- | --- | --- |
| `maxAngle` | `f32` | The largest lean. |
| `springConstant` | `f32` | The stiffness of the lean. |
| `springDamping` | `f32` | The damping of the lean. |

#### The struct `WheeledVehicleMotion3D.Options` of physics3d

A new wheeled vehicle on its chassis.

| Field | Type | Description |
| --- | --- | --- |
| `shape` | `object<Shape3D>` | The shape of the chassis. |
| `position` | `vec3` | The position. |
| `rotation` | `quat` | The rotation. |
| `mass` | `f32` | The mass. |
| `hasCenterOfMass` | `bool` | Whether `centerOfMass` is set. |
| `centerOfMass` | `vec3` | The center of mass. |
| `category` | `u32` | Its categories. |
| `mask` | `u32` | The categories it collides with. |
| `up` | `vec3` | The up direction. |
| `forward` | `vec3` | The forward direction. |
| `maxPitchRollAngle` | `f32` | The largest pitch or roll. |
| `wheels` | `list<struct<Wheel>>` | The wheels. |
| `engine` | `struct<VehicleEngine>` | The engine. |
| `gearbox` | `struct<Gearbox>` | The gearbox. |
| `differentials` | `list<struct<Differential>>` | The differentials. |
| `differentialLimitedSlipRatio` | `f32` | The limit of the slip between the differentials. |
| `antiRollBars` | `list<struct<AntiRollBar>>` | The anti-roll bars. |
| `hasLean` | `bool` | Whether `lean` is set. |
| `lean` | `struct<Lean>` | The lean. |
| `steeringSpeed` | `f32` | How fast it steers. |
| `highSpeedLock` | `f32` | The share of the steer that high speed keeps. |
| `highSpeed` | `f32` | The speed where the lock is whole. |

### `haylen.physics3d.TrackedVehicleMotion3D`

An interface. The motion of a tracked vehicle that a simulation made on its chassis. The C++ layer calls it through `physics3d::TrackedVehicleMotion3DClient` and implements it through `physics3d::TrackedVehicleMotion3DProvider`.

In Lua: The world moves characters and vehicles on the thread that steps it, and scripts reach them through `haylen.physics3d`.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `setInput(value: struct<Input>)` | Nothing | `any` | `unsupported` | Takes what the driver does. |
| `getEngineRPM()` | `f32` | `any` | None | Returns the turns of the engine each minute. |
| `getGear()` | `i32` | `any` | None | Returns the gear, negative for the gears backward and 0 for neutral. |
| `setGear(value: i32)` | Nothing | `any` | None | Shifts to a gear of a manual gearbox. |
| `getWheel(index: u64)` | `struct<WheeledVehicleMotion3D.WheelState>` | `any` | None | Returns the state of a wheel. |
| `release()` | Nothing | `any` | None | Ends the motion, which the vehicle calls once. |

#### The struct `TrackedVehicleMotion3D.Input` of physics3d

What the driver of a tracked vehicle does.

| Field | Type | Description |
| --- | --- | --- |
| `forward` | `f32` | The throttle, negative backward. |
| `leftRatio` | `f32` | The share of the left track. |
| `rightRatio` | `f32` | The share of the right track. |
| `brake` | `f32` | The brake. |

#### The struct `TrackedVehicleMotion3D.Wheel` of physics3d

A wheel of a tracked vehicle.

| Field | Type | Description |
| --- | --- | --- |
| `position` | `vec3` | The position on the chassis. |
| `suspensionDirection` | `vec3` | The direction of the suspension. |
| `up` | `vec3` | The up direction. |
| `forward` | `vec3` | The forward direction. |
| `suspensionMinLength` | `f32` | The shortest suspension. |
| `suspensionMaxLength` | `f32` | The longest suspension. |
| `suspensionFrequency` | `f32` | The frequency of the suspension. |
| `suspensionDamping` | `f32` | The damping of the suspension. |
| `radius` | `f32` | The radius. |
| `width` | `f32` | The width. |
| `longitudinalFriction` | `f32` | The friction along the track. |
| `lateralFriction` | `f32` | The friction across the track. |

#### The struct `TrackedVehicleMotion3D.Track` of physics3d

A track of a tracked vehicle.

| Field | Type | Description |
| --- | --- | --- |
| `wheels` | `list<u32>` | The wheels it runs over. |
| `drivenWheel` | `u32` | The wheel that drives it. |
| `inertia` | `f32` | The inertia. |
| `angularDamping` | `f32` | The damping. |
| `maxBrakeTorque` | `f32` | The largest torque of the brake. |
| `differentialRatio` | `f32` | The ratio of its differential. |

#### The struct `TrackedVehicleMotion3D.Options` of physics3d

A new tracked vehicle on its chassis.

| Field | Type | Description |
| --- | --- | --- |
| `shape` | `object<Shape3D>` | The shape of the chassis. |
| `position` | `vec3` | The position. |
| `rotation` | `quat` | The rotation. |
| `mass` | `f32` | The mass. |
| `hasCenterOfMass` | `bool` | Whether `centerOfMass` is set. |
| `centerOfMass` | `vec3` | The center of mass. |
| `category` | `u32` | Its categories. |
| `mask` | `u32` | The categories it collides with. |
| `up` | `vec3` | The up direction. |
| `forward` | `vec3` | The forward direction. |
| `maxPitchRollAngle` | `f32` | The largest pitch or roll. |
| `wheels` | `list<struct<Wheel>>` | The wheels. |
| `leftTrack` | `struct<Track>` | The left track. |
| `rightTrack` | `struct<Track>` | The right track. |
| `engine` | `struct<WheeledVehicleMotion3D.VehicleEngine>` | The engine. |
| `gearbox` | `struct<WheeledVehicleMotion3D.Gearbox>` | The gearbox. |

### `haylen.physics3d.Simulation3D`

An interface. The simulation of one 3D world, which a backend makes, in meters and seconds. The world checks every value before it reaches the simulation and calls it on the thread that steps the world, so a simulation trusts its input and needs no lock of its own, except the queries, which the threads of a batch run side by side while nothing changes the simulation. A body, a joint and a soft body are handles that name them while they live and never name what comes after them. The C++ layer calls it through `physics3d::Simulation3DClient` and implements it through `physics3d::Simulation3DProvider`.

In Lua: The world calls its simulation on the threads of its steps and queries, where Lua never runs, and scripts reach the simulation through the worlds, bodies and joints of `haylen.physics3d`.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `step(deltaSeconds: f32)` | `struct<StepReport>` | `any` | None | Advances the world by the time in the collision steps of its settings, allocating nothing once the lists of its events grew past the most events of a step. |
| `readEvents(events: sink<ContactFilter3D.Contact>)` | Nothing | `any` | None | Writes the events of the last step into the sink, with those that came between the steps, such as a body that the app woke, by kind and then by bodies, so the same steps repeat the same order. |
| `setContactFilter(filter: object<ContactFilter3D>)` | Nothing | `any` | None | Takes the filter that takes part in the contacts of the steps, or an object without its table for none, which the world changes only between steps. |
| `configure(options: struct<Settings>)` | Nothing | `any` | `unsupported` | Takes the settings that change while the world lives, the gravity, the steps, the sleep and the tuning of contacts, while the limits keep the values that the simulation was made with. |
| `getStats()` | `struct<Stats>` | `any` | None | Returns what the world holds and what its last step cost. |
| `drawDebug(target: object<debug.DebugDraw>)` | Nothing | `frame` | None | Draws the shapes of the bodies and soft bodies, in colors that tell static, kinematic, dynamic and sleeping bodies apart, and the joints with their limits, in meters. |
| `shiftOrigin(offset: vec3)` | Nothing | `any` | None | Moves every body, soft body and character by the opposite of the offset, so the point at the offset becomes the origin, without waking a body or changing a velocity. |
| `computeStateHash()` | `u64` | `any` | None | Hashes the whole state that the simulation advances bit for bit. |
| `saveState(bytes: sink<StatePiece3D>)` | Nothing | `any` | None | Writes the state that `computeStateHash` covers, with the state of the characters and of the contacts that the events follow, into the sink, in pieces that the caller appends in order. |
| `restoreState(state: bytes)` | `bool` | `any` | None | Takes back a state that `saveState` wrote in a simulation of the same layout, and returns false for a state it cannot read to its end, after which the simulation may hold a part of it. |
| `computeLayoutHash()` | `u64` | `any` | None | Hashes which bodies, soft bodies, joints, vehicles and characters the simulation holds, with the type of each body, so a state restores only into a simulation that holds the same. |
| `addBody(options: struct<BodyOptions>)` | `handle<Body>` | `any` | `invalid`, `unsupported` | Makes a body of options that the world checked, failing with `invalid` and a sentence that says what to change when the simulation cannot hold it, and returns 0 when the world holds `maxBodies` already. |
| `destroyBody(body: handle<Body>)` | Nothing | `any` | None | Destroys a body with its joints. |
| `isBodyValid(body: handle<Body>)` | `bool` | `any` | None | Tells whether a body lives. |
| `getBodyOwner(body: handle<Body>)` | `enum<BodyOwner>` | `any` | None | Returns who a body belongs to. |
| `setBodyOwner(body: handle<Body>, value: enum<BodyOwner>)` | Nothing | `any` | None | Hands a body to its owner, which it goes with. |
| `getBodySlot(body: handle<Body>)` | `u64` | `any` | None | Returns the slot of a body below `maxBodies`, where the world keeps its data of the body. |
| `getBodyType(body: handle<Body>)` | `enum<BodyType>` | `any` | None | Returns how a body moves. |
| `setBodyType(body: handle<Body>, value: enum<BodyType>)` | Nothing | `any` | None | Changes how a body moves. |
| `getMotionQuality(body: handle<Body>)` | `enum<MotionQuality>` | `any` | None | Returns how a body moves through what lies on its way. |
| `setMotionQuality(body: handle<Body>, value: enum<MotionQuality>)` | Nothing | `any` | None | Changes how a body moves through what lies on its way. |
| `getMotionLocks(body: handle<Body>)` | `struct<MotionLocks>` | `any` | None | Returns the locked axes of a body. |
| `setMotionLocks(body: handle<Body>, value: struct<MotionLocks>)` | Nothing | `any` | `unsupported` | Locks the axes of a body. |
| `getBodyTransform(body: handle<Body>)` | `struct<BodyTransform3D>` | `any` | None | Returns where a body stands. |
| `setBodyTransform(body: handle<Body>, value: struct<BodyTransform3D>)` | Nothing | `any` | `unsupported` | Moves a body at once. |
| `moveBody(body: handle<Body>, target: struct<BodyTransform3D>, seconds: f32)` | Nothing | `any` | `unsupported` | Moves a kinematic body to a transform over the seconds through its velocities. |
| `readBodyTransforms(bodies: list<handle<Body>>, values: view)` | Nothing | `any` | None | Copies the transforms of the bodies into the view, seven numbers each: `x`, `y`, `z` and the `x`, `y`, `z` and `w` of the rotation. |
| `writeBodyTransforms(bodies: list<handle<Body>>, values: view)` | Nothing | `any` | None | Moves the bodies to the transforms of the view, seven numbers each, as `readBodyTransforms` writes them. |
| `getBodyVector(body: handle<Body>, which: enum<BodyVector>)` | `vec3` | `any` | None | Returns a vector of a body. |
| `setBodyVector(body: handle<Body>, which: enum<BodyVector>, value: vec3)` | Nothing | `any` | None | Sets a vector of a body. |
| `getBodyValue(body: handle<Body>, which: enum<BodyValue>)` | `f32` | `any` | None | Returns a number of a body. |
| `setBodyValue(body: handle<Body>, which: enum<BodyValue>, value: f32)` | Nothing | `any` | None | Sets a number of a body. |
| `hasBodyFlag(body: handle<Body>, which: enum<BodyFlag>)` | `bool` | `any` | None | Returns a switch of a body. |
| `enableBodyFlag(body: handle<Body>, which: enum<BodyFlag>)` | Nothing | `any` | None | Turns a switch of a body on. |
| `disableBodyFlag(body: handle<Body>, which: enum<BodyFlag>)` | Nothing | `any` | None | Turns a switch of a body off. |
| `getCombineRule(body: handle<Body>, which: enum<BodyMaterial>)` | `enum<CombineRule>` | `any` | None | Returns how a part of the material of a body combines. |
| `setCombineRule(body: handle<Body>, which: enum<BodyMaterial>, value: enum<CombineRule>)` | Nothing | `any` | None | Changes how a part of the material of a body combines. |
| `resetMass(body: handle<Body>)` | Nothing | `any` | None | Forgets the mass, inertia and center of mass that were set, so the body takes them from its shape again. |
| `getVelocityAt(body: handle<Body>, point: vec3)` | `vec3` | `any` | None | Returns the velocity of the point of a body in the world. |
| `getBodyInverseInertia(body: handle<Body>)` | `mat3` | `any` | None | Returns the inverse inertia of a dynamic body in the axes of the world, with nothing on the axes that its locks hold. |
| `pushBody(body: handle<Body>, push: struct<Push>)` | Nothing | `any` | `unsupported` | Pushes a body. |
| `getBodyBounds(body: handle<Body>)` | `box3d` | `any` | None | Returns the box that holds a body. |
| `applyBuoyancy(body: handle<Body>, water: struct<Water>)` | `bool` | `any` | `unsupported` | Floats a dynamic body for the next step and tells whether any of it lies under the surface. |
| `takeBodyForces(body: handle<Body>)` | `struct<Forces>` | `any` | None | Takes the force and the torque that pushes gave a dynamic body for the next step and clears them, so a helper that moves the body applies them itself. |
| `addIgnoredPair(first: handle<Body>, second: handle<Body>)` | Nothing | `any` | None | Lets two bodies pass through each other until the pair is removed as often as it was added. |
| `removeIgnoredPair(first: handle<Body>, second: handle<Body>)` | Nothing | `any` | None | Removes a pair that `addIgnoredPair` added once. |
| `readJointRows(body: handle<Body>, rows: sink<JointRow>)` | Nothing | `any` | None | Writes the degrees that the enabled joints of a body hold it at, in the order of the slots of the joints, so the solve of an articulation that the body carries holds them with the mass of the whole tree. |
| `markJointSolved(joint: handle<Joint>, load: struct<Forces>)` | Nothing | `any` | `unsupported` | Tells the world that the solve of an articulation held the joint in this step with the load, so the next step leaves the joint out and reports that load. |
| `getBodyEvents(body: handle<Body>)` | `struct<Events>` | `any` | None | Returns the events that a body reports. |
| `setBodyEvents(body: handle<Body>, value: struct<Events>)` | Nothing | `any` | `unsupported` | Changes the events that a body reports. |
| `getBodyFilter(body: handle<Body>)` | `struct<Filter>` | `any` | None | Returns which bodies a body collides with. |
| `setBodyFilter(body: handle<Body>, value: struct<Filter>)` | Nothing | `any` | `unsupported` | Changes which bodies a body collides with. |
| `getBodyShape(body: handle<Body>)` | `object<Shape3D>` | `any` | None | Returns the shape that a body took, or its own copy of a mutable compound, which the caller releases. |
| `setBodyShape(body: handle<Body>, shape: object<Shape3D>)` | Nothing | `any` | `invalid` | Gives a body another shape of this backend. |
| `getChildCount(body: handle<Body>)` | `u64` | `any` | None | Returns the children of the own copy of a mutable compound of a body. |
| `addChild(body: handle<Body>, child: struct<ShapeChild3D>)` | `u64` | `any` | `invalid`, `unsupported` | Adds a child to the own copy of a mutable compound of a body and returns its index. |
| `removeChild(body: handle<Body>, index: u64)` | Nothing | `any` | None | Removes a child of the own copy of a mutable compound of a body. |
| `setChildTransform(body: handle<Body>, index: u64, transform: struct<BodyTransform3D>)` | Nothing | `any` | `unsupported` | Moves a child of the own copy of a mutable compound of a body. |
| `addJoint(options: struct<JointOptions>)` | `handle<Joint>` | `any` | `invalid`, `unsupported` | Makes a joint of options that the world checked, failing with `invalid` and a sentence when the simulation cannot hold it. |
| `destroyJoint(joint: handle<Joint>)` | Nothing | `any` | None | Destroys a joint. |
| `isJointValid(joint: handle<Joint>)` | `bool` | `any` | None | Tells whether a joint lives. |
| `getJointType(joint: handle<Joint>)` | `enum<JointType>` | `any` | None | Returns what a joint holds. |
| `getJointBodies(joint: handle<Joint>)` | `struct<JointBodies>` | `any` | None | Returns the bodies of a joint. |
| `isJointEnabled(joint: handle<Joint>)` | `bool` | `any` | None | Tells whether a joint holds its bodies. |
| `enableJoint(joint: handle<Joint>)` | Nothing | `any` | None | Lets a joint hold its bodies. |
| `disableJoint(joint: handle<Joint>)` | Nothing | `any` | None | Lets a joint free its bodies. |
| `getJointPriority(joint: handle<Joint>)` | `i32` | `any` | None | Returns the order that a joint solves in. |
| `setJointPriority(joint: handle<Joint>, value: i32)` | Nothing | `any` | None | Changes the order that a joint solves in. |
| `getJointLoad(joint: handle<Joint>)` | `struct<Load>` | `any` | None | Returns the force and torque that held a joint in the last step. |
| `getJointValue(joint: handle<Joint>, which: enum<JointValue>)` | `f32` | `any` | None | Returns a number of a joint. |
| `setJointValue(joint: handle<Joint>, which: enum<JointValue>, value: f32)` | Nothing | `any` | None | Sets a number of a joint. |
| `setJointLimits(joint: handle<Joint>, lower: f32, upper: f32)` | Nothing | `any` | None | Sets both limits of a joint. |
| `getLimitSpring(joint: handle<Joint>)` | `struct<Spring>` | `any` | None | Returns the spring of the limits of a joint. |
| `setLimitSpring(joint: handle<Joint>, value: struct<Spring>)` | Nothing | `any` | `unsupported` | Changes the spring of the limits of a joint. |
| `getJointMotor(joint: handle<Joint>, slot: enum<MotorSlot>)` | `struct<Motor>` | `any` | None | Returns a motor of a joint. |
| `setJointMotor(joint: handle<Joint>, slot: enum<MotorSlot>, value: struct<Motor>)` | Nothing | `any` | `unsupported` | Changes a motor of a joint. |
| `getTargetRotation(joint: handle<Joint>)` | `quat` | `any` | None | Returns the rotation that the motors of a joint drive. |
| `setTargetRotation(joint: handle<Joint>, value: quat)` | Nothing | `any` | None | Changes the rotation that the motors of a joint drive. |
| `getTargetAngularVelocity(joint: handle<Joint>)` | `vec3` | `any` | None | Returns the angular velocity that the motors of a joint drive. |
| `setTargetAngularVelocity(joint: handle<Joint>, value: vec3)` | Nothing | `any` | None | Changes the angular velocity that the motors of a joint drive. |
| `getJointAxis(joint: handle<Joint>, axis: enum<JointAxis>)` | `struct<AxisSettings>` | `any` | None | Returns how a six degrees joint holds an axis. |
| `setJointAxis(joint: handle<Joint>, axis: enum<JointAxis>, value: struct<AxisSettings>)` | Nothing | `any` | `unsupported` | Changes how a six degrees joint holds an axis. |
| `createCharacter(options: struct<CharacterMotion3D.Options>)` | `object<CharacterMotion3D>` | `any` | `invalid`, `unsupported` | Makes the motion of a character of options that the character checked, which collides with the bodies whose category its mask takes and with the other characters of the simulation. |
| `createRigidCharacter(options: struct<RigidCharacterMotion3D.Options>)` | `object<RigidCharacterMotion3D>` | `any` | `invalid`, `unsupported` | Makes the motion of a rigid character of options that the character checked, a dynamic body with its rotation locked. |
| `createWheeledVehicle(chassis: handle<Body>, options: struct<WheeledVehicleMotion3D.Options>)` | `object<WheeledVehicleMotion3D>` | `any` | `invalid`, `unsupported` | Makes the motion of a wheeled vehicle of options that the vehicle checked on its chassis, a dynamic body that then belongs to the vehicle. |
| `createTrackedVehicle(chassis: handle<Body>, options: struct<TrackedVehicleMotion3D.Options>)` | `object<TrackedVehicleMotion3D>` | `any` | `invalid`, `unsupported` | Makes the motion of a tracked vehicle of options that the vehicle checked on its chassis. |
| `addSoftBody(options: struct<SoftBodyOptions>)` | `handle<SoftBody>` | `any` | `invalid`, `unsupported` | Makes a soft body of options that the world checked and returns 0 when the world holds `maxBodies` already, which never reaches the queries, the events or the contact filter. |
| `destroySoftBody(softBody: handle<SoftBody>)` | Nothing | `any` | None | Destroys a soft body. |
| `isSoftBodyValid(softBody: handle<SoftBody>)` | `bool` | `any` | None | Tells whether a soft body lives. |
| `getSoftBodyBounds(softBody: handle<SoftBody>)` | `box3d` | `any` | None | Returns the box that holds a soft body. |
| `isSoftBodyAwake(softBody: handle<SoftBody>)` | `bool` | `any` | None | Tells whether a soft body is awake. |
| `wakeSoftBody(softBody: handle<SoftBody>)` | Nothing | `any` | None | Wakes a soft body. |
| `sleepSoftBody(softBody: handle<SoftBody>)` | Nothing | `any` | None | Puts a soft body to sleep. |
| `getSoftBodyIterations(softBody: handle<SoftBody>)` | `i32` | `any` | None | Returns the steps of the solver of a soft body. |
| `setSoftBodyIterations(softBody: handle<SoftBody>, value: i32)` | Nothing | `any` | None | Changes the steps of the solver of a soft body. |
| `getSoftBodyValue(softBody: handle<SoftBody>, which: enum<SoftBodyValue>)` | `f32` | `any` | None | Returns a number of a soft body. |
| `setSoftBodyValue(softBody: handle<SoftBody>, which: enum<SoftBodyValue>, value: f32)` | Nothing | `any` | None | Sets a number of a soft body. |
| `getSoftBodyFilter(softBody: handle<SoftBody>)` | `struct<Filter>` | `any` | None | Returns which bodies a soft body collides with. |
| `setSoftBodyFilter(softBody: handle<SoftBody>, value: struct<Filter>)` | Nothing | `any` | `unsupported` | Changes which bodies a soft body collides with. |
| `readSoftBodyVertices(softBody: handle<SoftBody>, which: enum<VertexData>, values: view)` | Nothing | `any` | None | Copies three numbers of each vertex of a soft body into the view. |
| `writeSoftBodyVelocities(softBody: handle<SoftBody>, values: view)` | Nothing | `any` | None | Gives the vertices of a soft body the velocities of the view, three numbers each. |
| `isSoftBodyVertexPinned(softBody: handle<SoftBody>, vertex: u32)` | `bool` | `any` | None | Tells whether a vertex of a soft body is pinned. |
| `pinSoftBodyVertex(softBody: handle<SoftBody>, vertex: u32)` | Nothing | `any` | None | Pins a vertex of a soft body, which stops. |
| `unpinSoftBodyVertex(softBody: handle<SoftBody>, vertex: u32)` | Nothing | `any` | None | Frees a pinned vertex of a soft body, which takes its share of the mass of the template. |
| `moveSoftBodyVertex(softBody: handle<SoftBody>, vertex: u32, target: vec3, seconds: f32)` | Nothing | `any` | None | Gives a pinned vertex the velocity that takes it to the target in the seconds. |
| `blowSoftBody(softBody: handle<SoftBody>, air: struct<Air>)` | Nothing | `any` | `unsupported` | Drags the faces of an awake soft body toward the velocity of the air for the next step, each by the part of its area that faces the air. |
| `skinSoftBody(softBody: handle<SoftBody>, skin: struct<Skin>)` | Nothing | `any` | `unsupported` | Skins the vertices of a soft body by the matrices of its joints in the world. |
| `collectSoftBodies(box: box3d, mask: u32, softBodies: sink<SoftBodyEntry>)` | Nothing | `any` | None | Writes the soft bodies whose bounds overlap the box and whose category the mask takes into the sink. |
| `collectActiveBodies(bodies: sink<BodyEntry>)` | Nothing | `any` | None | Writes the bodies that are awake into the sink. |
| `collectBodies(bodies: sink<BodyEntry>)` | Nothing | `any` | None | Writes every rigid body into the sink, in the order of their slots. |
| `collectJoints(joints: sink<JointEntry>)` | Nothing | `any` | None | Writes every joint into the sink, in the order of their slots. |
| `getBounds()` | `box3d` | `any` | None | Returns the box that holds every body, which is empty without bodies. |
| `castRay(ray: struct<Ray>, collect: enum<Collect>, filter: struct<QueryFilter>)` | `struct<Hit>` | `any` | `unsupported` | Returns the closest hit of a ray, or any hit, which a query that changes nothing runs on any thread beside the other queries. |
| `castRayAll(ray: struct<Ray>, filter: struct<QueryFilter>, hits: sink<Hit>)` | Nothing | `any` | `unsupported` | Writes every hit of a ray into the sink, sorted from the start of the ray. |
| `castShape(cast: struct<ShapeCast>, collect: enum<Collect>, filter: struct<QueryFilter>)` | `struct<Hit>` | `any` | `invalid`, `unsupported` | Returns the closest hit of a shape of this backend that moves, or any hit. |
| `castShapeAll(cast: struct<ShapeCast>, filter: struct<QueryFilter>, hits: sink<Hit>)` | Nothing | `any` | `invalid`, `unsupported` | Writes every hit of a shape that moves into the sink, sorted from its start. |
| `collideShape(placed: struct<PlacedShape>, filter: struct<QueryFilter>, hits: sink<Hit>)` | Nothing | `any` | `invalid`, `unsupported` | Writes every part of a body that a shape overlaps where it stands into the sink, with the depth of each overlap. |
| `collideContacts(placed: struct<PlacedShape>, filter: struct<QueryFilter>, hits: sink<Hit>)` | Nothing | `any` | `invalid`, `unsupported` | Writes the points where a shape touches the parts of the bodies near it into the sink, as the contacts of bodies take them, sorted by body, part and place. |
| `collidePoint(point: vec3, filter: struct<QueryFilter>, bodies: sink<BodyEntry>)` | Nothing | `any` | `unsupported` | Writes the bodies whose shape holds the point into the sink, each once. |
| `collideSphere(sphere: struct<Sphere>, filter: struct<QueryFilter>, bodies: sink<BodyEntry>)` | Nothing | `any` | `unsupported` | Writes the bodies whose shape overlaps the sphere into the sink, each once. |
| `overlapBounds(box: box3d, filter: struct<QueryFilter>, bodies: sink<BodyEntry>)` | Nothing | `any` | `unsupported` | Writes the bodies whose bounds overlap the box into the sink, which the broad phase alone answers. |
| `release()` | Nothing | `any` | None | Ends the simulation with its bodies, joints and soft bodies, which the world calls once. |

#### The enum `Simulation3D.BodyType` of physics3d

How a body moves.

| Value | Description |
| --- | --- |
| `static` | The body never moves. |
| `kinematic` | The body moves by its velocity and pushes dynamic bodies without feeling them. |
| `dynamic` | The body moves by the forces and contacts it feels. |

#### The enum `Simulation3D.MotionQuality` of physics3d

How a body moves through what lies on its way.

| Value | Description |
| --- | --- |
| `discrete` | The body moves by steps. |
| `linearCast` | The body sweeps along its motion, so a fast body never passes through a thin one. |

#### The enum `Simulation3D.CombineRule` of physics3d

How the materials of two bodies combine into the material of their contact.

| Value | Description |
| --- | --- |
| `average` | The mean of both. |
| `minimum` | The smaller one. |
| `multiply` | The product of both. |
| `maximum` | The larger one. |

#### The enum `Simulation3D.BodyOwner` of physics3d

Who a body belongs to.

| Value | Description |
| --- | --- |
| `world` | The world. |
| `character` | A character that made it and moves it. |
| `vehicle` | A vehicle that made it and moves it. |
| `articulation` | An articulation that made it and moves it. |

#### The enum `Simulation3D.BodyVector` of physics3d

A vector of a body.

| Value | Description |
| --- | --- |
| `linearVelocity` | The velocity, in meters each second. |
| `angularVelocity` | The angular velocity, in radians each second. |
| `centerOfMass` | The center of mass in the body. |
| `inertia` | The inertia about the axes of the body. |
| `worldCenter` | The center of mass in the world. |

#### The enum `Simulation3D.BodyValue` of physics3d

A number of a body.

| Value | Description |
| --- | --- |
| `mass` | The mass, in kilograms. |
| `linearDamping` | The damping of the velocity. |
| `angularDamping` | The damping of the angular velocity. |
| `gravityScale` | The share of the gravity. |
| `maxLinearSpeed` | The highest speed, in meters each second. |
| `maxAngularSpeed` | The highest angular speed, in radians each second. |
| `friction` | The friction. |
| `restitution` | The bounce. |

#### The enum `Simulation3D.BodyFlag` of physics3d

A switch of a body.

| Value | Description |
| --- | --- |
| `sleepEnabled` | Whether the body falls asleep at rest. |
| `awake` | Whether the body is awake. |
| `sensor` | Whether the body only detects what enters it. |
| `collideWithStatic` | Whether a kinematic body or a sensor detects static bodies. |
| `enhancedInternalEdgeRemoval` | Whether the body slides over the inner edges of meshes without catching on them. |
| `enabled` | Whether the body takes part in the simulation. |

#### The enum `Simulation3D.PushKind` of physics3d

How a push moves a body.

| Value | Description |
| --- | --- |
| `force` | A force, in newtons, over the next step. |
| `impulse` | An impulse, in newton seconds, at once. |
| `torque` | A torque, in newton meters, over the next step. |
| `angularImpulse` | An angular impulse at once. |

#### The enum `Simulation3D.BodyMaterial` of physics3d

A part of the material of a body.

| Value | Description |
| --- | --- |
| `friction` | The friction. |
| `restitution` | The bounce. |

#### The enum `Simulation3D.JointType` of physics3d

What a joint holds.

| Value | Description |
| --- | --- |
| `fixed` | Both bodies as one. |
| `point` | One point of both bodies. |
| `distance` | The distance between a point of each body. |
| `hinge` | A turn around one axis. |
| `slider` | A slide along one axis. |
| `cone` | A turn within a cone. |
| `swingTwist` | A swing within a cone and a twist around its axis. |
| `sixDof` | Each axis of motion and turn by its own settings. |
| `path` | A point of the second body along a path of the first one. |
| `gear` | Two hinges that turn together. |
| `rackAndPinion` | A hinge and a slider that move together. |
| `pulley` | Two bodies on a rope over two fixed points. |

#### The enum `Simulation3D.JointAxis` of physics3d

An axis of a six degrees joint.

| Value | Description |
| --- | --- |
| `x` | The motion along x. |
| `y` | The motion along y. |
| `z` | The motion along z. |
| `rotationX` | The turn around x. |
| `rotationY` | The turn around y. |
| `rotationZ` | The turn around z. |

#### The enum `Simulation3D.AxisMode` of physics3d

How a six degrees joint holds an axis.

| Value | Description |
| --- | --- |
| `free` | It holds nothing. |
| `limited` | It holds the axis between its limits. |
| `fixed` | It holds the axis still. |

#### The enum `Simulation3D.SpringMode` of physics3d

How a spring is given.

| Value | Description |
| --- | --- |
| `frequency` | By its frequency in hertz and its damping ratio. |
| `stiffness` | By its stiffness and its damping. |

#### The enum `Simulation3D.MotorState` of physics3d

What a motor drives.

| Value | Description |
| --- | --- |
| `off` | Nothing. |
| `velocity` | A velocity. |
| `position` | A position. |

#### The enum `Simulation3D.PathRotation` of physics3d

How a body on a path turns.

| Value | Description |
| --- | --- |
| `free` | Freely. |
| `aroundTangent` | Only around the tangent of the path. |
| `aroundNormal` | Only around the normal of the path. |
| `aroundBinormal` | Only around the binormal of the path. |
| `withPath` | With the frame of the path. |
| `fixed` | Not at all. |

#### The enum `Simulation3D.JointValue` of physics3d

A number of a joint.

| Value | Description |
| --- | --- |
| `lower` | The lower limit. |
| `upper` | The upper limit. |
| `friction` | The friction. |
| `halfConeAngle` | Half of the angle of the cone. |
| `planeHalfConeAngle` | Half of the angle of the cone in the plane. |
| `ratio` | The ratio of a gear, a rack or a pulley. |
| `angle` | The angle of a hinge. |
| `position` | The position of a slider. |
| `length` | The length of a distance joint or a pulley. |
| `fraction` | The place along a path. |

#### The enum `Simulation3D.MotorSlot` of physics3d

A motor of a joint.

| Value | Description |
| --- | --- |
| `main` | The motor of a hinge, a slider or the twist. |
| `swing` | The motor of the swing. |
| `x` | The motor along x. |
| `y` | The motor along y. |
| `z` | The motor along z. |
| `rotationX` | The motor around x. |
| `rotationY` | The motor around y. |
| `rotationZ` | The motor around z. |

#### The enum `Simulation3D.SplineKind` of physics3d

The kind of the curve of a path.

| Value | Description |
| --- | --- |
| `linear` | Straight lines. |
| `catmullRom` | A Catmull-Rom spline. |
| `quadraticBezier` | Quadratic Bezier segments. |
| `bezier` | Cubic Bezier segments. |
| `bSpline` | A uniform B-spline. |
| `nurbs` | A NURBS curve. |

#### The enum `Simulation3D.Collect` of physics3d

Which hit of a cast to return.

| Value | Description |
| --- | --- |
| `closest` | The closest hit. |
| `any` | The first hit found. |

#### The enum `Simulation3D.SoftBodyValue` of physics3d

A number of a soft body.

| Value | Description |
| --- | --- |
| `pressure` | The pressure inside. |
| `linearDamping` | The damping of the velocities. |
| `maxLinearSpeed` | The highest speed. |
| `gravityScale` | The share of the gravity. |
| `friction` | The friction. |
| `restitution` | The bounce. |
| `vertexRadius` | The radius of each vertex. |
| `volume` | The volume inside. |

#### The enum `Simulation3D.VertexData` of physics3d

What a reading of the vertices of a soft body holds.

| Value | Description |
| --- | --- |
| `position` | The positions. |
| `velocity` | The velocities. |
| `normal` | The normals. |

#### The struct `Simulation3D.Settings` of physics3d

The settings of a world, in meters and seconds.

| Field | Type | Description |
| --- | --- | --- |
| `gravity` | `vec3` | The gravity, in meters each second squared. |
| `collisionSteps` | `i32` | The collision steps of each step. |
| `velocitySteps` | `i32` | The steps of the solver of velocities. |
| `positionSteps` | `i32` | The steps of the solver of positions. |
| `sleepEnabled` | `bool` | Whether bodies at rest fall asleep. |
| `timeBeforeSleep` | `f32` | The seconds at rest before a body sleeps. |
| `sleepVelocity` | `f32` | The speed under which a body rests. |
| `speculativeContactDistance` | `f32` | How far ahead contacts begin. |
| `penetrationSlop` | `f32` | How deep bodies overlap without a push. |
| `restitutionThreshold` | `f32` | The speed under which bodies stop bouncing. |
| `hitThreshold` | `f32` | The speed above which a contact is a hit. |
| `maxBodies` | `i32` | The most bodies. |
| `maxBodyPairs` | `i32` | The most pairs of bodies near each other. |
| `maxContactConstraints` | `i32` | The most contacts. |
| `threads` | `i32` | The threads that a step runs on. |
| `interpolate` | `bool` | Whether the world interpolates the bodies between steps. |
| `enhancedInternalEdgeRemoval` | `bool` | Whether bodies slide over the inner edges of meshes by default. |

#### The struct `Simulation3D.Stats` of physics3d

What a world holds and what its last step cost.

| Field | Type | Description |
| --- | --- | --- |
| `bodies` | `i32` | The bodies. |
| `softBodies` | `i32` | The soft bodies. |
| `activeBodies` | `i32` | The bodies that are awake. |
| `stepThreads` | `i32` | The threads of the last step. |
| `stepMilliseconds` | `f32` | The milliseconds of the last step. |
| `temporaryMemory` | `u64` | The bytes of the memory of steps. |
| `temporaryMemoryPeak` | `u64` | The most bytes that a step took. |

#### The struct `Simulation3D.StepReport` of physics3d

The limits that a step ran into, whose contacts it left out.

| Field | Type | Description |
| --- | --- | --- |
| `bodyPairsFull` | `bool` | Whether the pairs of bodies ran out. |
| `contactConstraintsFull` | `bool` | Whether the contacts ran out. |

#### The struct `Simulation3D.MotionLocks` of physics3d

The axes that a body cannot move or turn along.

| Field | Type | Description |
| --- | --- | --- |
| `x` | `bool` | Along x. |
| `y` | `bool` | Along y. |
| `z` | `bool` | Along z. |
| `rotationX` | `bool` | Around x. |
| `rotationY` | `bool` | Around y. |
| `rotationZ` | `bool` | Around z. |

#### The struct `Simulation3D.Events` of physics3d

The events that a body reports.

| Field | Type | Description |
| --- | --- | --- |
| `contact` | `bool` | Contacts that begin and end. |
| `persist` | `bool` | Contacts that continue. |
| `hit` | `bool` | Hits. |
| `sensor` | `bool` | What enters and leaves a sensor. |
| `sleep` | `bool` | Sleep and wake. |

#### The struct `Simulation3D.Filter` of physics3d

Which bodies collide.

| Field | Type | Description |
| --- | --- | --- |
| `category` | `u32` | The categories of the body. |
| `mask` | `u32` | The categories it collides with. |
| `group` | `i32` | The group, whose bodies never collide with each other when it is not 0. |

#### The struct `Simulation3D.BodyOptions` of physics3d

A new body, whose chain carries the structs that a backend of a plugin reads while it makes the body, such as the material of a solver of its own, which a backend that does not know a struct marked as required refuses with `unsupported`.

| Field | Type | Description |
| --- | --- | --- |
| `type` | `enum<BodyType>` | How it moves. |
| `shape` | `object<Shape3D>` | The shape, which the simulation holds while the body has it. |
| `position` | `vec3` | The position. |
| `rotation` | `quat` | The rotation. |
| `linearVelocity` | `vec3` | The velocity. |
| `angularVelocity` | `vec3` | The angular velocity. |
| `motionQuality` | `enum<MotionQuality>` | How it moves through what lies on its way. |
| `locks` | `struct<MotionLocks>` | The locked axes. |
| `hasMass` | `bool` | Whether `mass` is set, while the shape gives it otherwise. |
| `mass` | `f32` | The mass. |
| `hasInertia` | `bool` | Whether `inertia` is set. |
| `inertia` | `vec3` | The inertia. |
| `hasCenterOfMass` | `bool` | Whether `centerOfMass` is set. |
| `centerOfMass` | `vec3` | The center of mass. |
| `linearDamping` | `f32` | The damping of the velocity. |
| `angularDamping` | `f32` | The damping of the angular velocity. |
| `gravityScale` | `f32` | The share of the gravity. |
| `maxLinearSpeed` | `f32` | The highest speed. |
| `maxAngularSpeed` | `f32` | The highest angular speed. |
| `friction` | `f32` | The friction. |
| `restitution` | `f32` | The bounce. |
| `frictionCombine` | `enum<CombineRule>` | How the friction combines. |
| `restitutionCombine` | `enum<CombineRule>` | How the bounce combines. |
| `sleepEnabled` | `bool` | Whether it falls asleep at rest. |
| `sensor` | `bool` | Whether it only detects what enters it. |
| `collideWithStatic` | `bool` | Whether it detects static bodies as a kinematic body or a sensor. |
| `enhancedInternalEdgeRemoval` | `bool` | Whether it slides over the inner edges of meshes. |
| `enabled` | `bool` | Whether it takes part in the simulation. |
| `filter` | `struct<Filter>` | Which bodies it collides with. |
| `events` | `struct<Events>` | The events it reports. |

#### The struct `Simulation3D.Water` of physics3d

A surface of water that floats a body for the next step.

| Field | Type | Description |
| --- | --- | --- |
| `surface` | `vec3` | A point of the surface. |
| `normal` | `vec3` | The normal of the surface. |
| `buoyancy` | `f32` | The share of the weight of the water that pushes up. |
| `linearDrag` | `f32` | The drag of the motion. |
| `angularDrag` | `f32` | The drag of the turn. |
| `flow` | `vec3` | The velocity of the water. |
| `gravity` | `vec3` | The gravity of the world. |
| `deltaSeconds` | `f32` | The time of the next step. |
| `wake` | `bool` | Whether the push wakes the body. |

#### The struct `Simulation3D.Push` of physics3d

A push of a body.

| Field | Type | Description |
| --- | --- | --- |
| `kind` | `enum<PushKind>` | How it moves the body. |
| `value` | `vec3` | The force, impulse, torque or angular impulse. |
| `hasPoint` | `bool` | Whether `point` is set, while a force or an impulse acts at the center of mass otherwise. |
| `point` | `vec3` | The point it acts at, in the world. |
| `wake` | `bool` | Whether it wakes the body, while it acts only on an awake body otherwise. |

#### The struct `Simulation3D.Forces` of physics3d

A force and a torque about the center of mass of a body.

| Field | Type | Description |
| --- | --- | --- |
| `force` | `vec3` | The force, in newtons. |
| `torque` | `vec3` | The torque, in newton meters. |

#### The struct `Simulation3D.Spring` of physics3d

A spring.

| Field | Type | Description |
| --- | --- | --- |
| `mode` | `enum<SpringMode>` | How it is given. |
| `frequency` | `f32` | The frequency, in hertz. |
| `stiffness` | `f32` | The stiffness. |
| `damping` | `f32` | The damping. |

#### The struct `Simulation3D.Motor` of physics3d

A motor of a joint.

| Field | Type | Description |
| --- | --- | --- |
| `state` | `enum<MotorState>` | What it drives. |
| `targetVelocity` | `f32` | The velocity it drives. |
| `targetPosition` | `f32` | The position it drives. |
| `maxForce` | `f32` | The largest force, in newtons. |
| `maxTorque` | `f32` | The largest torque, in newton meters. |
| `spring` | `struct<Spring>` | The spring that drives a position. |

#### The struct `Simulation3D.AxisSettings` of physics3d

How a six degrees joint holds an axis.

| Field | Type | Description |
| --- | --- | --- |
| `mode` | `enum<AxisMode>` | How it holds the axis. |
| `lower` | `f32` | The lower limit. |
| `upper` | `f32` | The upper limit. |
| `limitSpring` | `struct<Spring>` | The spring of the limits. |
| `friction` | `f32` | The friction. |
| `motor` | `struct<Motor>` | The motor. |

#### The struct `Simulation3D.Load` of physics3d

The load that held a joint in the last step.

| Field | Type | Description |
| --- | --- | --- |
| `force` | `f32` | The force, in newtons. |
| `torque` | `f32` | The torque, in newton meters. |

#### The struct `Simulation3D.Spline` of physics3d

The curve of a path.

| Field | Type | Description |
| --- | --- | --- |
| `kind` | `enum<SplineKind>` | The kind. |
| `points` | `list<vec3>` | The points. |
| `closed` | `bool` | Whether it closes. |
| `alpha` | `f32` | The alpha of a Catmull-Rom spline. |
| `tension` | `f32` | The tension of a Catmull-Rom spline. |
| `degree` | `i32` | The degree of a NURBS curve. |
| `weights` | `list<f32>` | The weights of a NURBS curve. |
| `knots` | `list<f32>` | The knots of a NURBS curve. |

#### The struct `Simulation3D.JointOptions` of physics3d

A new joint, between the first body and the second one or the world.

| Field | Type | Description |
| --- | --- | --- |
| `type` | `enum<JointType>` | What it holds. |
| `first` | `handle<Body>` | The first body. |
| `second` | `handle<Body>` | The second body, or 0 for the world. |
| `point` | `vec3` | The point it holds. |
| `hasSecondPoint` | `bool` | Whether `secondPoint` is set. |
| `secondPoint` | `vec3` | The point of the second body. |
| `axis` | `vec3` | The axis. |
| `normal` | `vec3` | The normal. |
| `secondAxis` | `vec3` | The axis of the second body. |
| `hasLower` | `bool` | Whether `lower` is set. |
| `lower` | `f32` | The lower limit. |
| `hasUpper` | `bool` | Whether `upper` is set. |
| `upper` | `f32` | The upper limit. |
| `limitSpring` | `struct<Spring>` | The spring of the limits. |
| `friction` | `f32` | The friction. |
| `halfConeAngle` | `f32` | Half of the angle of the cone. |
| `planeHalfConeAngle` | `f32` | Half of the angle of the cone in the plane. |
| `motor` | `struct<Motor>` | The main motor. |
| `swingMotor` | `struct<Motor>` | The motor of the swing. |
| `targetRotation` | `quat` | The rotation that the motors drive. |
| `targetAngularVelocity` | `vec3` | The angular velocity that the motors drive. |
| `axes` | `list<struct<AxisSettings>>` | The six axes of a six degrees joint. |
| `hasPath` | `bool` | Whether `path` is set. |
| `path` | `struct<Spline>` | The path. |
| `pathRotation` | `enum<PathRotation>` | How the body on the path turns. |
| `pathFraction` | `f32` | Where along the path it starts. |
| `ratio` | `f32` | The ratio of a gear, a rack or a pulley. |
| `firstJoint` | `handle<Joint>` | The first joint that a gear or a rack couples. |
| `secondJoint` | `handle<Joint>` | The second joint that a gear or a rack couples. |
| `fixedPoint` | `vec3` | The fixed point of the rope of the first body. |
| `secondFixedPoint` | `vec3` | The fixed point of the rope of the second body. |
| `priority` | `i32` | The order it solves in. |
| `velocitySteps` | `i32` | The steps of velocities it asks for. |
| `positionSteps` | `i32` | The steps of positions it asks for. |
| `collideConnected` | `bool` | Whether the bodies it holds collide. |
| `enabled` | `bool` | Whether it holds them. |
| `hasBreakForce` | `bool` | Whether `breakForce` is set. |
| `breakForce` | `f32` | The force that breaks it. |
| `hasBreakTorque` | `bool` | Whether `breakTorque` is set. |
| `breakTorque` | `f32` | The torque that breaks it. |

#### The struct `Simulation3D.JointRow` of physics3d

A degree that a joint holds a body at, in the world, for the solve of an articulation that the body carries.

| Field | Type | Description |
| --- | --- | --- |
| `joint` | `handle<Joint>` | The joint. |
| `other` | `handle<Body>` | The other body, or 0 for the world. |
| `turn` | `bool` | Whether the row turns the body. |
| `otherTurn` | `bool` | Whether the row turns the other body. |
| `point` | `vec3` | The point of the body. |
| `otherPoint` | `vec3` | The point of the other body. |
| `direction` | `vec3` | The direction of the body. |
| `otherDirection` | `vec3` | The direction of the other body. |
| `depth` | `f32` | How far the measure of the row stands short of where it holds it. |
| `velocity` | `f32` | The velocity that the row drives the measure at. |
| `lower` | `f32` | The lower bound of the force. |
| `upper` | `f32` | The upper bound of the force. |
| `hasSpring` | `bool` | Whether `spring` is set. |
| `spring` | `struct<Spring>` | The spring that closes the depth. |

#### The struct `Simulation3D.JointBodies` of physics3d

The bodies of a joint.

| Field | Type | Description |
| --- | --- | --- |
| `first` | `handle<Body>` | The first body. |
| `second` | `handle<Body>` | The second body, or 0 for the world. |

#### The struct `Simulation3D.BodyEntry` of physics3d

A body.

| Field | Type | Description |
| --- | --- | --- |
| `body` | `handle<Body>` | The body. |

#### The struct `Simulation3D.JointEntry` of physics3d

A joint.

| Field | Type | Description |
| --- | --- | --- |
| `joint` | `handle<Joint>` | The joint. |

#### The struct `Simulation3D.SoftBodyEntry` of physics3d

A soft body.

| Field | Type | Description |
| --- | --- | --- |
| `softBody` | `handle<SoftBody>` | The soft body. |

#### The struct `Simulation3D.Ray` of physics3d

A ray of a finite length.

| Field | Type | Description |
| --- | --- | --- |
| `origin` | `vec3` | The start. |
| `direction` | `vec3` | The direction of unit length. |
| `length` | `f32` | The length, in meters. |

#### The struct `Simulation3D.Sphere` of physics3d

A sphere.

| Field | Type | Description |
| --- | --- | --- |
| `center` | `vec3` | The center. |
| `radius` | `f32` | The radius. |

#### The struct `Simulation3D.QueryFilter` of physics3d

The filter of a query.

| Field | Type | Description |
| --- | --- | --- |
| `mask` | `u32` | The categories it meets. |
| `sensors` | `bool` | Whether it meets sensors. |
| `ignored` | `list<handle<Body>>` | The bodies it skips. |

#### The struct `Simulation3D.Hit` of physics3d

A hit of a query, where a cast fills the fraction along its length and an overlap fills the depth.

| Field | Type | Description |
| --- | --- | --- |
| `found` | `bool` | Whether there is a hit. |
| `body` | `handle<Body>` | The body. |
| `point` | `vec3` | The point. |
| `normal` | `vec3` | The normal. |
| `fraction` | `f32` | The fraction along the cast. |
| `depth` | `f32` | The depth of an overlap. |
| `child` | `i32` | The child of a compound, or -1. |

#### The struct `Simulation3D.ShapeCast` of physics3d

A shape that moves through the world.

| Field | Type | Description |
| --- | --- | --- |
| `shape` | `object<Shape3D>` | The shape. |
| `start` | `struct<BodyTransform3D>` | Where it starts. |
| `motion` | `vec3` | How far it moves. |

#### The struct `Simulation3D.PlacedShape` of physics3d

A shape where it stands.

| Field | Type | Description |
| --- | --- | --- |
| `shape` | `object<Shape3D>` | The shape. |
| `transform` | `struct<BodyTransform3D>` | Where it stands. |

#### The struct `Simulation3D.Air` of physics3d

The air that drags the faces of a soft body for the next step.

| Field | Type | Description |
| --- | --- | --- |
| `velocity` | `vec3` | The velocity of the air. |
| `drag` | `f32` | The drag. |
| `acceleration` | `bool` | Whether the drag is a share of the difference each second, while it is a force for each square meter otherwise. |
| `deltaSeconds` | `f32` | The time of the next step. |

#### The struct `Simulation3D.Skin` of physics3d

The joints that skin a soft body.

| Field | Type | Description |
| --- | --- | --- |
| `matrices` | `list<mat4>` | The matrices of the joints in the world. |
| `hard` | `bool` | Whether the skinned vertices move to their places at once. |

#### The struct `Simulation3D.SoftBodyOptions` of physics3d

A new soft body.

| Field | Type | Description |
| --- | --- | --- |
| `shape` | `object<SoftBodyShape3D>` | The template. |
| `position` | `vec3` | The position. |
| `rotation` | `quat` | The rotation. |
| `iterations` | `i32` | The steps of its solver. |
| `pressure` | `f32` | The pressure inside. |
| `linearDamping` | `f32` | The damping. |
| `maxLinearSpeed` | `f32` | The highest speed. |
| `gravityScale` | `f32` | The share of the gravity. |
| `friction` | `f32` | The friction. |
| `restitution` | `f32` | The bounce. |
| `vertexRadius` | `f32` | The radius of each vertex. |
| `sleepEnabled` | `bool` | Whether it falls asleep at rest. |
| `doubleSided` | `bool` | Whether its faces collide on both sides. |
| `filter` | `struct<Filter>` | Which bodies it collides with. |

### `haylen.physics3d.Backend3D`

An interface. A physics engine that simulates 3D worlds by name, such as the built-in `jolt`, and makes the shapes and the templates of soft bodies that the worlds of its own share. The C++ layer calls it through `physics3d::Backend3DClient` and implements it through `physics3d::Backend3DProvider`.

In Lua: Backends simulate on the threads of the steps of their worlds, where Lua never runs, and scripts list them with `physics3d.backends` and choose one with the `backend` option of `physics3d.world`.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `getName()` | `string` | `any` | None | Returns the name. |
| `createSimulation(options: struct<Simulation3D.Settings>)` | `object<Simulation3D>` | `any` | `failed`, `unsupported` | Makes the simulation of a new world with settings that the world checked. |
| `createShape(options: struct<ShapeSettings>)` | `object<Shape3D>` | `any` | `invalid`, `unsupported` | Makes a shape of settings that the engine checked, on any thread, failing with `invalid` and a sentence that says what to change when the backend cannot hold the shape. |
| `createSoftBodyShape(options: struct<SoftBodyShapeSettings>)` | `object<SoftBodyShape3D>` | `any` | `invalid`, `unsupported` | Makes a template of soft bodies of settings that the engine checked, on any thread. |

#### The enum `Backend3D.ShapeKind` of physics3d

The geometry of a shape.

| Value | Description |
| --- | --- |
| `sphere` | A sphere of `radius`. |
| `box` | A box of `size`, with `convexRadius` when `hasConvexRadius` is set. |
| `capsule` | A capsule of `height` between the centers of its caps and `radius`. |
| `taperedCapsule` | A capsule of `height` with `topRadius` and `bottomRadius`. |
| `cylinder` | A cylinder of `height` and `radius`, with `convexRadius` when `hasConvexRadius` is set. |
| `taperedCylinder` | A cylinder of `height` with `topRadius` and `bottomRadius`, with `convexRadius` when `hasConvexRadius` is set. |
| `convexHull` | The hull of `points` with `convexRadius`. |
| `mesh` | The triangles of `positions`, three numbers for each vertex, and `indices`, three for each triangle. |
| `heightField` | A grid of `sampleCount` by `sampleCount` `heights`, with `scale`, `offset` and the `holes` of its cells. |
| `plane` | The half space under the plane of `normal` and `distance`, as large as `halfExtent`. |
| `staticCompound` | The `children` in one shape that never changes. |
| `mutableCompound` | The `children` in one shape, of which each body takes its own copy that changes. |
| `scaled` | The `shape` scaled by `scale`. |
| `offsetCenterOfMass` | The `shape` with its center of mass moved by `offset`. |

#### The enum `Backend3D.Bend` of physics3d

How the faces of a template resist bending.

| Value | Description |
| --- | --- |
| `none` | They bend freely. |
| `distance` | Through the distance between the far corners of two faces. |
| `dihedral` | Through the angle between two faces. |

#### The enum `Backend3D.Tether` of physics3d

How the vertices of a template stay near the pinned ones.

| Value | Description |
| --- | --- |
| `none` | They stay free. |
| `straight` | Within the straight distance of the rest shape. |
| `geodesic` | Within the distance along the faces of the rest shape. |

#### The struct `Backend3D.ShapeSettings` of physics3d

A shape that the engine checked, which takes the fields that its kind names.

| Field | Type | Description |
| --- | --- | --- |
| `kind` | `enum<ShapeKind>` | The geometry. |
| `density` | `f32` | The density, in kilograms for each cubic meter. |
| `radius` | `f32` | The radius, in meters. |
| `size` | `vec3` | The size of a box, in meters. |
| `height` | `f32` | The height, in meters. |
| `topRadius` | `f32` | The radius at the top, in meters. |
| `bottomRadius` | `f32` | The radius at the bottom, in meters. |
| `hasConvexRadius` | `bool` | Whether `convexRadius` is set, while the backend chooses one otherwise. |
| `convexRadius` | `f32` | The radius that rounds the edges, in meters. |
| `points` | `list<vec3>` | The points of a hull, in meters. |
| `positions` | `list<f32>` | The vertices of a mesh, three numbers each, in meters. |
| `indices` | `list<u32>` | The vertices of the triangles of a mesh, three for each triangle. |
| `heights` | `list<f32>` | The heights of a height field, by rows. |
| `sampleCount` | `i32` | The samples of a side of a height field. |
| `scale` | `vec3` | The scale of a height field or of a scaled shape. |
| `offset` | `vec3` | The offset of a height field or of the center of mass. |
| `holes` | `list<u32>` | The cells of a height field that hold nothing. |
| `normal` | `vec3` | The normal of a plane. |
| `distance` | `f32` | The distance of a plane from the origin, in meters. |
| `halfExtent` | `f32` | Half of the size of a plane, in meters. |
| `children` | `list<struct<ShapeChild3D>>` | The children of a compound. |
| `shape` | `object<Shape3D>` | The shape that a scaled shape or a moved center of mass wraps. |

#### The struct `Backend3D.Edge` of physics3d

An edge of a template.

| Field | Type | Description |
| --- | --- | --- |
| `first` | `u32` | The first vertex. |
| `second` | `u32` | The second vertex. |
| `bend` | `bool` | Whether the edge resists bending instead of stretching. |

#### The struct `Backend3D.SkinWeight` of physics3d

The weight of a joint on a skinned vertex.

| Field | Type | Description |
| --- | --- | --- |
| `joint` | `u32` | The joint. |
| `weight` | `f32` | The weight. |

#### The struct `Backend3D.SkinnedVertex` of physics3d

A vertex that the joints of a skeleton hold near their pose.

| Field | Type | Description |
| --- | --- | --- |
| `vertex` | `u32` | The vertex. |
| `weights` | `list<struct<SkinWeight>>` | The four weights. |
| `maxDistance` | `f32` | How far the vertex moves from its skinned place, in meters. |
| `hasBackStopDistance` | `bool` | Whether `backStopDistance` is set. |
| `backStopDistance` | `f32` | How far the vertex moves behind its skinned place, in meters. |
| `backStopRadius` | `f32` | The radius of the sphere that keeps the vertex out, in meters. |

#### The struct `Backend3D.SoftBodyShapeSettings` of physics3d

A template of soft bodies that the engine checked.

| Field | Type | Description |
| --- | --- | --- |
| `vertices` | `list<vec3>` | The vertices at rest, in meters. |
| `faces` | `list<u32>` | The vertices of the faces, three for each face. |
| `edges` | `list<struct<Edge>>` | The edges. |
| `tetrahedra` | `list<u32>` | The vertices of the tetrahedra, four for each one. |
| `pinned` | `list<u32>` | The vertices that never move by themselves. |
| `mass` | `f32` | The mass, in kilograms. |
| `stretchCompliance` | `f32` | How much the edges stretch. |
| `shearCompliance` | `f32` | How much the faces shear. |
| `bend` | `enum<Bend>` | How the faces resist bending. |
| `bendCompliance` | `f32` | How much the faces bend. |
| `volumeCompliance` | `f32` | How much the tetrahedra change their volume. |
| `tether` | `enum<Tether>` | How the vertices stay near the pinned ones. |
| `tetherStretch` | `f32` | How far past their tether the vertices stretch. |
| `inverseBinds` | `list<mat4>` | The inverse bind matrices of the joints that skin the template. |
| `skinned` | `list<struct<SkinnedVertex>>` | The skinned vertices. |

### `haylen.physics3d.StepHook3D`

An interface. A function that runs at one phase of every step of a world, such as a plugin that pushes the bodies of a world before it advances or reads where they went after it. The C++ layer calls it through `physics3d::StepHook3DClient` and implements it through `physics3d::StepHook3DProvider`.

In Lua: Scripts add the hooks of a world with `world:addStepHook` of `haylen.physics3d`, which takes a function.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `run(world: handle<World>, deltaSeconds: f32)` | Nothing | `frame` | `failed` | Runs at the phase of the step. |

### `haylen.physics3d.Backends3D`

A registry service. The backends that simulate the 3D worlds of an app, by name, with the built-in `jolt` among them. The key `physics3d.backend` of `haylen.json` chooses the backend of new worlds and shapes, which is the first one added without it, and a backend that leaves destroys the worlds that it simulates. The C++ layer calls it through `physics3d::Backends3DClient` and implements it through `physics3d::Backends3DProvider`.

In Lua: Backends simulate on the threads of the steps of their worlds, where Lua never runs, and scripts list them with `physics3d.backends` and choose one with the `backend` option of `physics3d.world`.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `add(backend: object<Backend3D>, owner: owner)` | `handle<Backend>` | `frame` | `invalid`, `stale` | Adds a backend under the owner, failing with `invalid` for a name that another backend holds. |
| `remove(backend: handle<Backend>)` | Nothing | `frame` | `stale` | Removes a backend and destroys the worlds that it simulates. |
| `find(name: string)` | `object<Backend3D>` | `frame` | `notFound` | Returns the backend of a name, such as the built-in `jolt` that a backend of a plugin wraps, which stays valid while the backend is added. |

### `haylen.physics3d.Worlds3D`

A singleton service. The 3D physics worlds that the plugin made for the worlds of nodes, as handles, with the step hooks that plugins add to them. The C++ layer calls it through `physics3d::Worlds3DClient` and implements it through `physics3d::Worlds3DProvider`.

In Lua: Scripts reach the worlds through `physics3d.world` and add their hooks with `world:addStepHook`.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `listWorlds(worlds: sink<World>)` | Nothing | `frame` | None | Writes the worlds that live into the sink. |
| `addStepHook(world: handle<World>, phase: enum<StepPhase>, hook: object<StepHook3D>, owner: owner)` | `handle<StepHook>` | `frame` | `stale` | Adds a hook that runs at a phase of every step of a world until it is removed, its owner ends or the world ends. |
| `removeStepHook(hook: handle<StepHook>)` | Nothing | `frame` | `stale` | Removes a hook. |

#### The enum `Worlds3D.StepPhase` of physics3d

When a hook runs in a step.

| Value | Description |
| --- | --- |
| `before` | Before the simulation advances, where forces apply. |
| `after` | After the simulation advanced, where the new positions are known. |

#### The struct `Worlds3D.World` of physics3d

A world that lives.

| Field | Type | Description |
| --- | --- | --- |
| `world` | `handle<World>` | The world. |
| `backend` | `string` | The name of the backend that simulates it. |

## The context platform

The services of the platform of the engine, which the runtime of each platform provides for the capabilities it has and plugins extend: what the platform and the device are, the folders of the user data of apps, what the system reports while the app runs, such as the theme and the languages, the screen reader, the audio of apps in the background, the network of the app, the screen that asks the person to turn the device, the size of a window without a desktop, the links that later processes of the app forward, the fonts of the system, the decoder of video files, the displays of the device, the screen around the app, its safe area, the desktop, the clipboard, the gamepads, the text input, the outputs of the app on other displays, the audio output, the speakers of its route, the native parts of plugins with their calls, screens and answers, the reports of native crashes, the displays that plugins show the app on and the events of the window and of the player.

#### The enum `AnswerState` of platform

How the system answered a call that it may refuse.

| Value | Description |
| --- | --- |
| `granted` | The call did its work. |
| `prompt` | The system did not show the prompt that the call needs, such as a browser without a recent input of the person. |
| `denied` | The person or the system refused the call. |
| `unsupported` | The platform has no such capability, or the project of the app lacks a requirement. |

#### The struct `AnswerRequirement` of platform

What the app lacks for a call, such as a feature of the permissions policy of a page.

| Field | Type | Description |
| --- | --- | --- |
| `kind` | `string` | The kind of the requirement, such as `permissionsPolicy`. |
| `name` | `string` | The name of what is missing. |
| `file` | `string` | The file of the app that adds it. |
| `snippet` | `string` | What the file takes. |

#### The struct `Answer` of platform

The answer of a call that the system may refuse, which the engine hands the app as a state of one vocabulary on every platform.

| Field | Type | Description |
| --- | --- | --- |
| `state` | `enum<AnswerState>` | How the system answered. |
| `missing` | `list<struct<AnswerRequirement>>` | What the app lacks, for an answer of `unsupported`. |
| `message` | `string` | The sentence that says why the call did not do its work, or an empty text. |

#### The struct `EdgeInsets` of platform

Insets from the edges of the window, in framebuffer pixels.

| Field | Type | Description |
| --- | --- | --- |
| `left` | `f32` | The inset from the left edge. |
| `top` | `f32` | The inset from the top edge. |
| `right` | `f32` | The inset from the right edge. |
| `bottom` | `f32` | The inset from the bottom edge. |

#### The struct `GpuSurface` of platform

A surface that the GPU device of the app draws into, with the size of its drawable and of the window that shows it in pixels. The window is larger while the app caps its pixel density.

| Field | Type | Description |
| --- | --- | --- |
| `kind` | `enum<gpu.SurfaceKind>` | What the handles are. |
| `layer` | `u64` | The layer of a `metalLayer` surface or the visual of a `directComposition` surface. |
| `window` | `u64` | The window of the surface. |
| `display` | `u64` | The display or the process that the window belongs to, or the device of DirectComposition of a `directComposition` surface. |
| `canvas` | `string` | The selector of the canvas of a `webCanvas` surface. |
| `gl` | `u64` | The context of a `gl` surface. |
| `width` | `i32` | The width of the drawable. |
| `height` | `i32` | The height of the drawable. |
| `windowWidth` | `i32` | The width of the window. |
| `windowHeight` | `i32` | The height of the window. |
| `sampleCount` | `i32` | The samples of each pixel. |
| `vsync` | `bool` | Whether the surface presents at the refresh of its display. |
| `transparent` | `bool` | Whether the window shows what lies behind it through the alpha of its pixels. |
| `detached` | `bool` | Whether the window of the surface is gone for now, such as the window of an Android activity in the background. A device that draws through the context of the window starts on it without a drawable, any other device starts without a surface, and the runtime hands the device the window once it comes back. |

### `haylen.platform.BackgroundHold`

An interface. One hold of the time in the background, which lasts until its owner ends or it is released. The C++ layer calls it through `platform::BackgroundHoldClient` and implements it through `platform::BackgroundHoldProvider`.

In Lua: The storage of the engine holds the time in the background for the writes that scripts start through `haylen.storage` and `haylen.preferences`, and Lua runs no frame while the platform suspends the app.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `release()` | Nothing | `any` | None | Ends the hold, unless its owner ended it first, which lets the system suspend the app once no other hold lasts, and lets the object go. The provider releases the expiry of the hold on the frame thread, as it releases every callback. |

### `haylen.platform.WebSocketConnection`

An interface. One connection of `haylen.platform.WebSockets`, which sends on the frame thread. The one who opened it lets it go once with `release`, which ends the connection without reporting anything more, and no call reaches it after that. The C++ layer calls it through `platform::WebSocketConnectionClient` and implements it through `platform::WebSocketConnectionProvider`.

In Lua: the module `haylen.net` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `send(data: bytes, kind: enum<MessageKind>)` | Nothing | `frame` | `failed` | Sends a message on the open connection. |
| `close(code: i32, reason: string)` | Nothing | `frame` | None | Starts the closing handshake, or ends a connection that has not opened yet, which then reports its closed event. |
| `getBufferedAmount()` | `u64` | `frame` | None | Returns the bytes of the messages sent that still wait to be written to the network. |
| `release()` | Nothing | `frame` | None | Ends the connection without reporting anything more and lets the object go. |

#### The enum `WebSocketConnection.MessageKind` of platform

The kind of a message.

| Value | Description |
| --- | --- |
| `text` | A message of text in UTF-8. |
| `binary` | A message of bytes. |

### `haylen.platform.PeerConnection`

An interface. One connection of `haylen.platform.PeerConnections`, which signals and sends on the frame thread. The one who opened it lets it go once with `release`, which ends the connection without reporting anything more, so the other side hears it close, and no call reaches it after that. The C++ layer calls it through `platform::PeerConnectionClient` and implements it through `platform::PeerConnectionProvider`.

In Lua: the module `haylen.net` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `offer()` | Nothing | `frame` | `failed` | Starts the connection on this side, which then reports the signals that the other side needs. |
| `signal(text: string)` | Nothing | `frame` | `failed` | Hands the connection a signal that the other side reported, as the other side reported it. |
| `send(channel: enum<Channel>, data: bytes)` | Nothing | `frame` | `failed` | Sends a message on a channel of the open connection. |
| `release()` | Nothing | `frame` | None | Ends the connection without reporting anything more and lets the object go. |

#### The enum `PeerConnection.Channel` of platform

How a channel delivers its messages.

| Value | Description |
| --- | --- |
| `reliableOrdered` | Every message once and in order. |
| `reliableUnordered` | Every message once in any order. |
| `unreliable` | A message at most once, which nothing sends again. |

### `haylen.platform.WebTransportConnection`

An interface. One connection of `haylen.platform.WebTransports`, one session with its streams and its datagrams, which writes on the frame thread. The one who opened it lets it go once with `release`, also from inside its events, which closes the session without reporting anything more, so the server hears it close, and no call reaches it after that. The C++ layer calls it through `platform::WebTransportConnectionClient` and implements it through `platform::WebTransportConnectionProvider`.

In Lua: the module `haylen.net` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `openStream(bidirectional: bool)` | `i64` | `frame` | `failed` | Opens a stream of the open connection. The connection takes its bytes at once, whether or not the server knows it yet, and the server hears of it with its first bytes at the latest. It fails while the server allows no more streams, besides on the page of a browser, where the stream and its bytes wait until the server allows it. |
| `write(stream: i64, data: bytes)` | Nothing | `frame` | `failed` | Writes bytes on a stream. The bytes for a stream that the server stopped, or that ended with its connection, are dropped, since the events of the connection tell it. |
| `finishStream(stream: i64)` | Nothing | `frame` | `failed` | Ends the writing on a stream once the bytes before it left, so the server reads the end of the stream. |
| `resetStream(stream: i64, errorCode: u32)` | Nothing | `frame` | `failed` | Gives up both directions of a stream at once with an application error code: the bytes that wait are dropped, the server hears the code, and the stream reports nothing more. |
| `sendDatagram(data: bytes)` | Nothing | `frame` | `failed` | Sends bytes as one datagram of the session, which arrives whole at most once, in any order, or never. |
| `getBufferedAmount()` | `u64` | `frame` | None | Returns the bytes written on the streams that still wait to be written to the network. |
| `close(errorCode: u32, reason: string)` | Nothing | `frame` | None | Closes the session with an application error code and a reason, after which the connection reports nothing more. |
| `release()` | Nothing | `frame` | None | Closes the session, when it still lasts, without reporting anything more and lets the object go. |

### `haylen.platform.NativeView`

An interface. One view of `haylen.platform.NativeViews`, which the engine drives on the frame thread. The one who made it lets it go once with `release`, which removes the view without reporting anything more, and no call reaches it after that. The C++ layer calls it through `platform::NativeViewClient` and implements it through `platform::NativeViewProvider`.

In Lua: the module `haylen.ui` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `update(frame: struct<Frame>)` | Nothing | `frame` | `unsupported` | Places the view for the frame that the engine draws now, so the view moves with the content of the GUI around it. |
| `setParams(params: string)` | Nothing | `frame` | None | Hands the view the parameters that its node holds now. |
| `pointer(pointer: struct<Pointer>)` | Nothing | `frame` | `unsupported` | Hands a view of the `texture` or the `stream` mode a pointer that its node took, since the platform shows such a view only as a picture. |
| `key(key: struct<Key>)` | Nothing | `frame` | `unsupported` | Hands a view of the `texture` or the `stream` mode a key while its node holds the focus. |
| `text(text: string)` | Nothing | `frame` | None | Hands a view of the `texture` or the `stream` mode the text that a key typed while its node holds the focus. |
| `focus(entry: enum<FocusEntry>)` | Nothing | `frame` | None | Gives the view the focus of the keyboard as the focus of the GUI moves onto its node. |
| `blur()` | Nothing | `frame` | None | Takes the focus of the keyboard from the view as the focus of the GUI moves off its node, so the keys reach the GUI again. |
| `release()` | Nothing | `frame` | None | Removes the view without reporting anything more and lets the object go. |

#### The enum `NativeView.PointerKind` of platform

What a pointer did over the node of a view.

| Value | Description |
| --- | --- |
| `down` | The pointer went down. |
| `move` | The pointer moved. |
| `up` | The pointer went up. |
| `cancel` | The GUI took the pointer away, such as a drag that scrolls an area around the node, so the press ends without a release. |
| `wheel` | A wheel or a trackpad scrolled. |
| `enter` | The mouse or a pen that hovers came onto the node. |
| `leave` | The mouse or a pen that hovers left the node. |

#### The enum `NativeView.PointerDevice` of platform

What the pointer is.

| Value | Description |
| --- | --- |
| `mouse` | The mouse, or a trackpad that moves it. |
| `touch` | A finger. |
| `pen` | A pen. |

#### The enum `NativeView.PointerButton` of platform

The button of the mouse that a press or a release names.

| Value | Description |
| --- | --- |
| `left` | The left button, which a finger and a pen also press. |
| `right` | The right button. |
| `middle` | The middle button. |

#### The enum `NativeView.FocusEntry` of platform

Where a view takes the focus of the keyboard as the focus of the GUI moves onto its node.

| Value | Description |
| --- | --- |
| `first` | At its first control, as Tab and every other move of the focus of the GUI give it. |
| `last` | At its last control, as Shift and Tab give it. |

#### The struct `NativeView.Modifiers` of platform

The modifier keys held down.

| Field | Type | Description |
| --- | --- | --- |
| `shift` | `bool` | Whether a shift key is down. |
| `control` | `bool` | Whether a control key is down. |
| `alt` | `bool` | Whether an alt or option key is down. |
| `super` | `bool` | Whether a command, windows or super key is down. |

#### The struct `NativeView.Pointer` of platform

A pointer over the node of a view, in framebuffer pixels from the top left of the view before the transform of its node.

| Field | Type | Description |
| --- | --- | --- |
| `kind` | `enum<PointerKind>` | What the pointer did. |
| `device` | `enum<PointerDevice>` | What the pointer is. |
| `id` | `u64` | The id of the pointer among those of its device, which is 0 for the mouse. |
| `position` | `vec2` | Where the pointer is. |
| `button` | `enum<PointerButton>` | The button that went down or up. |
| `scroll` | `vec2` | How far a wheel scrolled in steps, or a trackpad in points of the screen, with positive values toward the top and the left. |
| `precise` | `bool` | Whether the scroll comes from a trackpad or another precise device. |
| `modifiers` | `struct<Modifiers>` | The modifier keys held down. |

#### The struct `NativeView.Key` of platform

A key that went down, repeated or went up while the node of a view held the focus.

| Field | Type | Description |
| --- | --- | --- |
| `key` | `string` | The name of the key as the Lua API names it, such as `a`, `enter` or `leftShift`, which stays valid while the call runs. |
| `down` | `bool` | Whether the key went down or repeated. |
| `repeat` | `bool` | Whether the key repeats as it stays down. |
| `modifiers` | `struct<Modifiers>` | The modifier keys held down. |

#### The struct `NativeView.Frame` of platform

Where a view lies in one frame, in framebuffer pixels of the window that shows it.

| Field | Type | Description |
| --- | --- | --- |
| `rect` | `rect` | The rectangle of the node before its transform. |
| `linear` | `vec4` | The linear part of the transform of the node about the origin of the window, by columns, which is the identity for a node without one. |
| `translation` | `vec2` | The translation of the transform of the node. |
| `clip` | `rect` | The part of the window that the view shows, after its transform, which the scroll areas and clips around the node set. |
| `radii` | `vec4` | The radii of the rounded corners of the view from the top left clockwise, which the radius of the style of its node sets. |
| `opacity` | `f32` | The opacity of the view from 0 to 1. |
| `visible` | `bool` | Whether the view shows, which a node that scrolled out of sight or whose GUI hides turns off. |
| `layer` | `u32` | The place of the view among the views and the overlays of the window, from 0 at the bottom. With the `overlays` stacking the view lies over everything of lower layers and under the overlay of its own layer. |
| `touchRegions` | `list<rect>` | The parts of the view that content of the GUI over it covers, where the pointer reaches the GUI and not the view. |
| `dragsHorizontally` | `bool` | Whether an area of the GUI around the view moves its content with a horizontal drag, such as a list that scrolls sideways, so a `cooperative` view hands such a drag that starts on it to the GUI once it passes the slop. |
| `dragsVertically` | `bool` | Whether an area of the GUI around the view moves its content with a vertical drag, such as a page that scrolls or a sheet, so a `cooperative` view hands such a drag that starts on it to the GUI once it passes the slop. |

### `haylen.platform.NativeOverlay`

An interface. One overlay of `haylen.platform.NativeViews`, a transparent surface that the platform stacks right over the native view of its layer and that the GPU device of the app draws the content of the GUI over that view into. The engine drives it on the frame thread, and the one who opened it lets it go once with `release`, after the GPU device let go of its surface. The C++ layer calls it through `platform::NativeOverlayClient` and implements it through `platform::NativeOverlayProvider`.

In Lua: the module `haylen.ui` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `update(frame: struct<Frame>)` | Nothing | `frame` | `unsupported` | Places the overlay for the frame that the engine draws now, before the GPU device presents its surface. |
| `getSurface()` | `struct<GpuSurface>` | `frame` | None | Returns the surface that the GPU device draws the overlay into, whose drawable follows the size of the rectangle of the last frame. |
| `release()` | Nothing | `frame` | None | Removes the overlay and lets the object go. |

#### The struct `NativeOverlay.Frame` of platform

Where an overlay lies in one frame.

| Field | Type | Description |
| --- | --- | --- |
| `rect` | `rect` | The part of the window that shows the overlay that the overlay covers, in framebuffer pixels, which its surface spans. |
| `layer` | `u32` | The layer of the view that the overlay lies over. |
| `visible` | `bool` | Whether the overlay shows, which an overlay that no content covers in a frame turns off. |

### `haylen.platform.NativeViewMaker`

An interface. The maker of one native view of a plugin, which a plugin adds to `haylen.platform.NativeViewMakers` and which makes the content of every node that names its plugin and its view. The C++ layer calls it through `platform::NativeViewMakerClient` and implements it through `platform::NativeViewMakerProvider`.

In Lua: the module `haylen.ui` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `make(request: struct<Request>, events: callback<NativeViews.Event>)` | `object<NativeViewContent>` | `frame` | `failed`, `unsupported` | Makes the content of a view. In the `layered` mode the content holds a child window of `parent`, which the platform places, clips and fades with its node. In the `stream` mode the plugin pushes the frames of the view into a video stream of its own and reports `ready` with the name of the stream. The callback takes the events of the plugin, the preferred size, a failure and the focus that leaves the view, on the frame thread, until the content is released. |

#### The struct `NativeViewMaker.Request` of platform

The view that a node asks a maker for.

| Field | Type | Description |
| --- | --- | --- |
| `id` | `u64` | The number of the view, which the calls of the bridge to the plugin name it by. |
| `params` | `string` | The parameters of the node as a JSON object. |
| `mode` | `enum<NativeViews.Mode>` | How the GUI shows the view. |
| `interaction` | `enum<NativeViews.Interaction>` | Who takes the pointer over the view. |
| `focusable` | `bool` | Whether the view takes the focus of the keyboard. |
| `parent` | `u64` | The native window that a view of the `layered` mode makes its child window in, the window of the app or of the output of the node, an `HWND` on Windows and a `Window` of X11 on Linux, or 0 in the `stream` mode. |

### `haylen.platform.NativeViewContent`

An interface. The content of one native view that a `haylen.platform.NativeViewMaker` made, which the platform drives on the frame thread and lets go once with `release`, after which no call reaches it. The C++ layer calls it through `platform::NativeViewContentClient` and implements it through `platform::NativeViewContentProvider`.

In Lua: the module `haylen.ui` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `getWindow()` | `u64` | `frame` | None | Returns the child window of a view of the `layered` mode, an `HWND` on Windows and a `Window` of X11 on Linux, or 0 in the `stream` mode. |
| `getAccessible()` | `string` | `frame` | None | Returns the root of the accessible tree of a view of the `layered` mode on the accessibility bus of Linux, the unique name of its connection and the path of its object joined by a colon, as `atk_plug_get_id` of ATK gives it, which the element of the node of the view embeds as its child. The platform reads it once the view is made. |
| `setParams(params: string)` | Nothing | `frame` | None | Takes the parameters that the node holds now, every time the app changes them. |
| `setVisible(visible: bool)` | Nothing | `frame` | None | Hears that the view hides or shows again, such as when its node scrolls out of sight. |
| `pointer(pointer: struct<NativeView.Pointer>)` | Nothing | `frame` | `unsupported` | In the `stream` mode, takes a pointer that the node takes over the picture of the view, in framebuffer pixels from the top left of the view. |
| `key(key: struct<NativeView.Key>)` | Nothing | `frame` | `unsupported` | In the `stream` mode, takes a key that the node takes while it holds the focus. |
| `text(text: string)` | Nothing | `frame` | None | In the `stream` mode, takes the text that a key typed while the node holds the focus. |
| `focus(entry: enum<NativeView.FocusEntry>)` | Nothing | `frame` | None | Takes the focus of the keyboard at the first or the last control of the view. |
| `release()` | Nothing | `frame` | None | Lets the content go, once its node leaves the GUI. |

### `haylen.platform.VideoReader`

An interface. A reader of the frames and the sound of one video file, which a decoder of video files opens and which the video of the engine reads. Most readers decode ahead of the playback on a worker of the task pool, one call at a time, and the video presents each frame at its time on its own clock. A reader with a clock of its own, such as the video element of a browser, plays by itself on the frame thread instead: the video tells it to play and to pause, follows its time and shows the newest frame it decoded. Such a reader may learn its size and its length after it opens, and answers a width of 0 until it knows them, while its reads of frames report its errors. The one who receives a reader lets it go once with `release`, and no call reaches it after that. The C++ layer calls it through `platform::VideoReaderClient` and implements it through `platform::VideoReaderProvider`.

In Lua: the module `haylen.video` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `getInfo()` | `struct<Info>` | `any` | None | Answers what the reader knows of its video. |
| `readFrame()` | `struct<Frame>` | `any` | `failed` | Decodes the next frame. A reader with a clock of its own hands its newest frame once, and `waiting` until it shows another one. |
| `readAudio(until: f64)` | `struct<Audio>` | `any` | `failed` | Decodes the audio up to a time. A reader with a clock of its own hands what played since the last call. |
| `seek(seconds: f64)` | Nothing | `any` | `failed` | Moves the decoding to a time, from where the next frame and the next samples come. |
| `play(rate: f64)` | Nothing | `frame` | None | Plays a reader with a clock of its own at a rate, while other readers ignore it. |
| `pause()` | Nothing | `frame` | None | Pauses a reader with a clock of its own, while other readers ignore it. |
| `getTime()` | `f64` | `frame` | None | Answers the time that a reader with a clock of its own shows, or 0 for other readers. |
| `release()` | Nothing | `any` | None | Lets the reader go, with the reader of its file. |

#### The enum `VideoReader.Read` of platform

What a read of a frame found.

| Value | Description |
| --- | --- |
| `frame` | A frame, which the read hands over. |
| `waiting` | No frame yet, as a reader with a clock of its own answers until it shows another frame. |
| `end` | The end of the video. |

#### The struct `VideoReader.Info` of platform

What the reader knows of its video.

| Field | Type | Description |
| --- | --- | --- |
| `duration` | `f64` | The length of the video in seconds. |
| `width` | `i32` | The width of the frames in pixels, or 0 while a reader with a clock of its own does not know it yet. |
| `height` | `i32` | The height of the frames in pixels. |
| `sampleRate` | `u32` | The samples per second of the audio of the video. |
| `channels` | `u32` | The channels of the audio, or 0 for a video without sound. |
| `clocked` | `bool` | Whether the reader plays by itself on a clock of its own. |

#### The struct `VideoReader.Frame` of platform

What a read of a frame found.

| Field | Type | Description |
| --- | --- | --- |
| `read` | `enum<Read>` | What the read found. |
| `pixels` | `bytes` | The picture of a frame as RGBA8 rows without padding, which stays valid until the next read of a frame. |
| `width` | `i32` | The width of the picture in pixels. |
| `height` | `i32` | The height of the picture in pixels. |
| `time` | `f64` | The time of the frame from the start of the video in seconds. |

#### The struct `VideoReader.Audio` of platform

The audio that a read of audio decoded.

| Field | Type | Description |
| --- | --- | --- |
| `samples` | `list<f32>` | The interleaved samples, which stay valid until the next read of audio. |
| `ended` | `bool` | Whether the audio ended. |

### `haylen.platform.BridgeHandler`

An interface. The handler of the calls of apps to one method, which a plugin adds to `haylen.platform.BridgeHandlers` and which answers each call exactly once through `resolve` of `haylen.platform.NativeReplies`, at once or later from any thread. The C++ layer calls it through `platform::BridgeHandlerClient` and implements it through `platform::BridgeHandlerProvider`.

In Lua: the module `haylen.bridge` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `call(call: struct<NativeCalls.Call>)` | Nothing | `frame` | `failed`, `unsupported` | Starts a call of the app, whose buffers and views stay valid until the function returns, so a handler that keeps a view takes its own reference through `haylen.platform.DataViews`. |
| `cancel(id: u64)` | Nothing | `frame` | None | Hears that the app gave a call up or that its timeout passed, so an answer that still comes is dropped. |

### `haylen.platform.ReloadHandler`

An interface. Decides how a changed file of a folder or an extension reloads in development, such as the sources of the runtime of another language, in the place of the rules of hot reload for those files. The C++ layer calls it through `platform::ReloadHandlerClient` and implements it through `platform::ReloadHandlerProvider`.

In Lua: Scripts add their handlers with `hotReload.addHandler`, which reaches hot reload through its C++ API.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `reload(path: string)` | `struct<Result>` | `frame` | `invalid`, `failed` | Reloads a file that changed or went away. A failure rejects the file with its sentence until the next save. |

#### The enum `ReloadHandler.Change` of platform

What the reload of a file did.

| Value | Description |
| --- | --- |
| `inPlace` | The file applied in place. |
| `nextLoad` | The next load of the file reads it. |
| `restart` | The file restarts the app. |

#### The struct `ReloadHandler.Result` of platform

What the reload of a file did and why.

| Field | Type | Description |
| --- | --- | --- |
| `change` | `enum<Change>` | What the reload did. |
| `reason` | `string` | The sentence that tells why, which the report of the batch shows. |

### `haylen.platform.ScreenOpener`

An interface. The opener of one screen of a plugin, such as a paywall or a sign-in flow, which a plugin adds to `haylen.platform.ScreenOpeners` and which ends each screen exactly once through `finishScreen` of `haylen.platform.NativeReplies`, at once or later from any thread. The C++ layer calls it through `platform::ScreenOpenerClient` and implements it through `platform::ScreenOpenerProvider`.

In Lua: the module `haylen.bridge` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `open(request: struct<Screens.Request>)` | Nothing | `frame` | `failed`, `unsupported` | Opens the screen over the app, which the engine covered already, whose buffers and views stay valid until the function returns. The screen ends with its result or with a failure, such as `cancelled` when the person closed it. |
| `cancel(id: u64)` | Nothing | `frame` | None | Hears that the app gave the screen up, so the opener closes it and still ends it, which uncovers the app. |

### `haylen.platform.VideoStream`

An interface. A video stream of a plugin, which the app draws through `videoStream` of the handle of the plugin and which keeps only the newest frame. It lives as long as the process, so the plugin keeps it for good. The C++ layer calls it through `platform::VideoStreamClient` and implements it through `platform::VideoStreamProvider`.

In Lua: the module `haylen.bridge` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `push(frame: struct<Frame>)` | Nothing | `any` | `invalid`, `unsupported` | Copies a frame into the stream, which the app shows from its next frame. A frame of another size resizes the stream. Fails with `invalid` for a stride shorter than a row or pixels that end before the last row. |
| `pushGpuFrame(frame: struct<gpu.PlatformFrame>, timestamp: f64, released: callback<Released>)` | Nothing | `any` | `invalid`, `unsupported` | Hands the stream a frame in a buffer of the platform, which the GPU converts into the image of the stream in the next frame of the app without a copy of its pixels on the CPU. A newer frame replaces one that the app has not received yet. The callback runs once on the frame thread when the GPU read the buffer for the conversion, or at once when the engine refuses the frame, so a producer that recycles its buffers, such as a pool of a camera, takes a buffer back only then. Fails with `invalid` for a size that is not positive, and with `unsupported` for a kind of buffer that the graphics API of the app does not import, with a message that names the kind and the API. |
| `importsGpuFrames(kind: enum<gpu.FrameKind>, format: enum<gpu.FrameFormat>)` | `bool` | `any` | None | Tells whether the graphics API of the app converts frames in buffers of the kind and the format without a copy on the CPU, which stays `false` until the app drew the stream once, so a producer that can hand over pixels instead pushes them until then. |

#### The struct `VideoStream.Released` of platform

A frame of a buffer that the engine let go of, which `pushGpuFrame` reports.

| Field | Type | Description |
| --- | --- | --- |
| `timestamp` | `f64` | The time of the frame that the engine let go of. |

#### The struct `VideoStream.Frame` of platform

A frame of the stream in the pixel format of the stream.

| Field | Type | Description |
| --- | --- | --- |
| `pixels` | `bytes` | The pixels, whose rows start `stride` bytes apart. |
| `width` | `u32` | The width in pixels. |
| `height` | `u32` | The height in pixels. |
| `stride` | `u32` | The bytes from the start of one row to the start of the next, at least four times the width. |
| `timestamp` | `f64` | The time of the frame in seconds, on a clock of the plugin's choice. |

### `haylen.platform.AudioStream`

An interface. An audio stream of a plugin, which the app plays through `audioStream` of the handle of the plugin from a ring of samples. It lives as long as the process, so the plugin keeps it for good. The C++ layer calls it through `platform::AudioStreamClient` and implements it through `platform::AudioStreamProvider`.

In Lua: the module `haylen.bridge` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `push(samples: bytes)` | `u64` | `any` | `invalid` | Writes frames of samples, interleaved by channel in the sample format of the stream, and drops the frames that do not fit while the ring is full. One thread at a time pushes into a stream. Fails with `invalid` for bytes that hold no whole number of frames. |

### `haylen.platform.Cover`

An interface. One cover of the app by native UI of a plugin, such as a share sheet or a dialog of the system, which lasts until it is released. The C++ layer calls it through `platform::CoverClient` and implements it through `platform::CoverProvider`.

In Lua: Native UI of plugins covers the app, and scripts hear the cover as the app turns inactive through `haylen.events`.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `release()` | Nothing | `any` | None | Ends the cover, which lets the app become active again once no other cover lasts, and lets the object go. |

### `haylen.platform.WindowsMessageHook`

An interface. A hook that a plugin adds to `haylen.platform.WindowsMessages`, which sees each message of the queue of the window of the app on Windows. The C++ layer calls it through `platform::WindowsMessageHookClient` and implements it through `platform::WindowsMessageHookProvider`.

In Lua: A hook answers each message as it arrives on the frame thread, and scripts hear the window through `haylen.window` and the events of the engine.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `message(message: struct<Message>)` | `bool` | `frame` | `failed`, `unsupported` | Sees a message, and answers whether it keeps the message from the window and from the hooks after it. |

#### The struct `WindowsMessageHook.Message` of platform

A message of the queue, as the `MSG` of Windows holds it.

| Field | Type | Description |
| --- | --- | --- |
| `window` | `u64` | The `HWND` that the message is for. |
| `message` | `u32` | The number of the message, such as `WM_HOTKEY`. |
| `wParam` | `u64` | The `WPARAM` of the message. |
| `lParam` | `i64` | The `LPARAM` of the message. |

### `haylen.platform.SocketConnection`

An interface. One TCP connection of `haylen.platform.Sockets`, which sends on the frame thread. The one who opened it lets it go once with `release`, which ends the connection without reporting anything more, and no call reaches it after that. The C++ layer calls it through `platform::SocketConnectionClient` and implements it through `platform::SocketConnectionProvider`.

In Lua: the module `haylen.net` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `send(data: bytes)` | Nothing | `frame` | `failed` | Sends bytes on the open connection. |
| `shutdownSend()` | Nothing | `frame` | `failed` | Ends the sending side once the bytes sent before are written, while the connection goes on receiving until the server ends its side. |
| `close()` | Nothing | `frame` | None | Ends the connection at once, which then reports its closed event. |
| `getBufferedAmount()` | `u64` | `frame` | None | Returns the bytes sent that still wait to be written to the network. |
| `release()` | Nothing | `frame` | None | Ends the connection without reporting anything more and lets the object go. |

### `haylen.platform.Accessibility`

A singleton service. The screen reader of the platform, which reads the tree of accessible elements of the interface of the app and says its announcements. The engine hands the platform the elements that changed since the last update, each known by an id that stays the same while it lives, and the platform reports the actions of the reader to the engine. The C++ layer calls it through `platform::AccessibilityClient` and implements it through `platform::AccessibilityProvider`.

Without a provider: This platform has no screen reader that apps reach, so the engine builds no tree of accessible elements.

In Lua: the module `haylen.accessibility` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `isWanted(output: u32)` | `bool` | `frame` | None | Answers whether the platform wants the tree of the window of the app or of an output now, such as while a screen reader runs and the window of the output holds elements, which the engine reads once per frame for the window and for every output that shows a GUI. |
| `update(update: struct<Update>)` | Nothing | `frame` | `invalid`, `unsupported` | Hands the platform the elements that changed since the last update, which the engine sends only while the platform wants the tree and only when something changed. It fails with `invalid` for an element without an id or under an element that the tree lacks, and with `unsupported` for what the screen reader of the platform does not take. |
| `announce(text: string, live: enum<Live>)` | Nothing | `frame` | None | Asks the screen reader to say a text that no element holds, such as a message of the app. |
| `setOutputMirror(mirror: struct<OutputMirror>)` | Nothing | `frame` | `unsupported` | Tells a platform whose screen reader reaches no element in the windows of outputs, such as iOS and iPadOS, whether it reads the GUIs on each output in the window of the app, as one group for each output after the elements of the window, with the label of those groups in the language of the app. While the mirror is on, such a platform wants the tree of every output while it wants the tree of the window. A platform that holds the elements of outputs in their windows ignores it. The engine calls it as it starts and whenever the mirror or its label changes. |

#### The enum `Accessibility.Role` of platform

What an element is to a screen reader.

| Value | Description |
| --- | --- |
| `group` | A group of elements, which a reader may skip or enter. |
| `text` | A text that the person reads. |
| `heading` | The heading of a part of the interface. |
| `image` | A picture with a label that describes it. |
| `button` | A button that the person presses. |
| `checkBox` | A box that the person checks and clears. |
| `switch` | A switch that the person turns on and off. |
| `radioGroup` | A group of radio buttons, of which one is checked. |
| `radioButton` | A radio button of a group. |
| `tabList` | The list of the tabs of a view. |
| `tab` | A tab of a tab list. |
| `slider` | A slider, which the person moves by steps. |
| `textField` | A field that the person types text into. |
| `comboBox` | A field that opens a list of choices. |
| `progressBar` | A bar that shows how far some work is. |
| `list` | A list of items. |
| `menu` | A list of choices that opens over the interface, such as a context menu or the list of a combo box. |
| `menuItem` | A choice of a menu. |
| `scrollArea` | An area whose content scrolls. |
| `link` | A link in a text, which opens what it names. |
| `dialog` | A dialog over the rest of the interface. |
| `alert` | A message that the reader tells the person at once. |
| `playArea` | The area where the app takes its own input, such as the play area of a game. |

#### The enum `Accessibility.State` of platform

A state of an element, which is the bit `1 << value` of the field `states` of the element.

| Value | Description |
| --- | --- |
| `disabled` | The element takes no action now. |
| `checked` | The box, the switch or the radio button is on. |
| `selected` | The item or the tab is selected. |
| `focused` | The element holds the focus of the interface. |
| `expanded` | The element shows what it holds, such as an open combo box. |
| `busy` | The element is still changing, so the reader waits before it reads it. |
| `modal` | The element is a presentation that hides what lies under it from the reader, such as a dialog or a sheet. |
| `clipsChildren` | The element shows only the part of each element under it that lies inside its bounds, such as a scroll area, the body of a dialog or a popup. |

#### The enum `Accessibility.Action` of platform

An action that a screen reader can take on an element, which is the bit `1 << value` of the field `actions` of the element.

| Value | Description |
| --- | --- |
| `focus` | Moves the focus of the interface to the element. |
| `activate` | Presses the element, as a tap or the accept of a keyboard does. |
| `increment` | Moves a slider one step up. |
| `decrement` | Moves a slider one step down. |
| `setSelection` | Selects a part of the text of a field, or moves its caret. |
| `replaceText` | Replaces the text of a field. |
| `scrollIntoView` | Scrolls the areas around the element until it shows. |
| `scrollForward` | Scrolls the content of an area one page forward. |
| `scrollBackward` | Scrolls the content of an area one page back. |
| `dismiss` | Closes the element the way the back of the system does, such as a dialog, a sheet or a message. |

#### The enum `Accessibility.Live` of platform

How a screen reader tells the person a change of an element or an announcement, as the live regions of the platforms do.

| Value | Description |
| --- | --- |
| `off` | The reader tells nothing until the person reaches the element. |
| `polite` | The reader tells it after what it says now. |
| `assertive` | The reader tells it at once, interrupting what it says now. |

#### The struct `Accessibility.Element` of platform

An element of the interface as a screen reader sees it, which an update hands over whole.

| Field | Type | Description |
| --- | --- | --- |
| `id` | `u64` | The id of the element, which no other element of the tree shares, stays the same while the element lives and is never 0. |
| `parent` | `u64` | The id of the parent of the element, or 0 for an element at the root. |
| `order` | `u32` | The place of the element among the children of its parent, in the order that a reader moves through them. |
| `bounds` | `rect` | The whole box of the element, in framebuffer pixels from the top left corner of the content of its parent, or of the window for an element at the root, so the platform places it on the screen by the offsets of its ancestors and cuts it to the part that its ancestors that clip their children show, where an element out of sight keeps a line without area on the edge of the clip. |
| `offset` | `vec2` | How far the content of the element scrolled, in framebuffer pixels that may hold fractions, which moves every element under it on the screen without an update of those elements. |
| `role` | `enum<Role>` | What the element is. |
| `roleDescription` | `string` | The name of the role that the reader says in place of the name of `role`, such as `gauge` for a slider that a plugin draws, or an empty text for the name of the role. The role keeps what the element does and the actions that the reader offers. |
| `label` | `string` | What the reader says for the element. |
| `value` | `string` | The value of the element, such as the text of a field or the position of a slider, or an empty text. |
| `hint` | `string` | What the element does, which the reader says after a pause, or an empty text. |
| `states` | `u32` | The states of the element, as the bits of `State`. |
| `actions` | `u32` | The actions that the reader can take on the element, as the bits of `Action`. |
| `live` | `enum<Live>` | How the reader tells the person a change of the label or the value of the element. |
| `nativeView` | `u64` | The number of the native view that the element shows, whose own elements a reader reaches inside the element in its place among the elements of the interface, or 0. |
| `graphemes` | `list<u32>` | The length in bytes of each character of the value, where a character is a letter with its marks, so a reader moves through the text by character, or an empty list for an element without text to move through. |
| `wordStarts` | `list<u32>` | The characters of the value where words start, by their place in `graphemes`. |
| `lineStarts` | `list<u32>` | The characters of the value where lines start as they show, by their place in `graphemes`. |
| `selectionStart` | `u32` | The first character of the selection of a field, or the place of its caret, by its place in `graphemes`. |
| `selectionEnd` | `u32` | The character after the selection of a field, which equals `selectionStart` for a caret. |

#### The struct `Accessibility.Update` of platform

The elements of the tree of the window of the app or of an output that changed since the last update of that tree.

| Field | Type | Description |
| --- | --- | --- |
| `output` | `u32` | The id of the output whose window holds the tree, or 0 for the window of the app. The bounds of the elements of an output lie in the pixels of its target, which the platform places where the window of the output shows the target. |
| `elements` | `list<struct<Element>>` | The elements that are new or changed, each one whole. |
| `removed` | `list<u64>` | The ids of the elements that went away, with every element under them. |
| `replaces` | `bool` | Whether the update holds every element of the tree, so the platform drops each element that it does not name. |
| `focused` | `u64` | The id of the element that holds the focus, or 0. |

#### The struct `Accessibility.OutputMirror` of platform

The mirror of the elements of the outputs in the window of the app.

| Field | Type | Description |
| --- | --- | --- |
| `enabled` | `bool` | Whether the window of the app mirrors the elements of the outputs. |
| `label` | `string` | The label of the group of each output, such as "On the external display". |

### `haylen.platform.BackgroundAudio`

A singleton service. The audio of an app in the background, on a platform that halts apps in the background unless they declare to the system that they play audio there, such as iOS and Android. The runtime of such a platform runs the frames of an app that plays there, so the mixer keeps its streams full. The C++ layer calls it through `platform::BackgroundAudioClient` and implements it through `platform::BackgroundAudioProvider`.

Without a provider: This platform keeps every app running in the background, so the audio of an app keeps playing there without a declaration.

In Lua: the module `haylen.audio` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `isDeclared()` | `bool` | `frame` | None | Answers whether the app declared to the system that it plays audio in the background, as its bundle or its manifest holds it. |
| `setEnabled(value: bool)` | Nothing | `frame` | None | Keeps the frames of an app that plays audio in the background running there, or lets the system halt them, which the engine asks for only within what the app declared. |

### `haylen.platform.BackgroundHolds`

A singleton service. The time that a platform which suspends apps in the background gives an app to finish what it started, such as the writes of the storage when the app goes to the background or stops. While any hold lasts, the platform keeps the process running in the background as far as its system allows, through the API that the system offers for it, and the system may end that time first, which the hold hears. The C++ layer calls it through `platform::BackgroundHoldsClient` and implements it through `platform::BackgroundHoldsProvider`.

Without a provider: This platform keeps every app running in the background, so what an app starts there finishes without a hold.

In Lua: The storage of the engine holds the time in the background for the writes that scripts start through `haylen.storage` and `haylen.preferences`, and Lua runs no frame while the platform suspends the app.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `hold(expired: callback<Expired>, options: struct<Options>)` | `object<BackgroundHold>` | `frame` | `invalid`, `stale`, `failed`, `unsupported` | Keeps the process running in the background until the owner ends, or until the hold is released, which ends it earlier. The expiry runs at most once, on any thread, when the system ends the time in the background first, and never after the hold ended. The holder releases the object of the hold in every case, also after its owner ended or its expiry ran. |

#### The struct `BackgroundHolds.Expired` of platform

What the expiry of a hold receives when the system ends the time in the background before the hold ends.

| Field | Type | Description |
| --- | --- | --- |
| `reason` | `string` | The reason that the hold was taken with. |

#### The struct `BackgroundHolds.Options` of platform

How a hold keeps the process running.

| Field | Type | Description |
| --- | --- | --- |
| `owner` | `owner` | The owner whose end ends the hold, which must not be 0. |
| `reason` | `string` | What the hold waits for, in a sentence that must not be empty. |

### `haylen.platform.Network`

A singleton service. What the platform tells of the network of the app: what the project of the app lacks for network access, which the failures of the sockets of the engine tell the person. The C++ layer calls it through `platform::NetworkClient` and implements it through `platform::NetworkProvider`.

Without a provider: This platform does not gate the network access of an app in the project of the app, so it has nothing to explain.

In Lua: the module `haylen.net` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `getRequirement()` | `string` | `frame` | None | Answers the sentence that the network failures of the engine end with while the project of the app lacks what network access needs, or an empty text. |

### `haylen.platform.WebSockets`

A singleton service. The WebSocket client of a platform whose apps open no connection of their own on the event loop of the engine, such as the page of a browser, which the WebSockets of the engine connect through instead. The runtime of the platform provides it, and a port brings its own. The C++ layer calls it through `platform::WebSocketsClient` and implements it through `platform::WebSocketsProvider`.

Without a provider: This platform runs the WebSockets of the engine on the sockets of the event loop of the engine.

In Lua: the module `haylen.net` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `open(url: string, protocols: list<string>, events: callback<Event>)` | `object<WebSocketConnection>` | `frame` | `failed`, `unsupported` | Opens a connection to a `ws://` or `wss://` address that offers the subprotocols, and reports what happens to it through the callback on the frame thread until the connection closes or the one who opened it releases it. |

#### The enum `WebSockets.EventKind` of platform

What happened to a connection.

| Value | Description |
| --- | --- |
| `opened` | The connection opened with the subprotocol that the server chose. |
| `received` | A message of the server arrived whole. |
| `failed` | The connection failed, which a closed event follows. |
| `closed` | The connection ended, after which it reports nothing more. |

#### The struct `WebSockets.Event` of platform

What happened to a connection, with what it carries.

| Field | Type | Description |
| --- | --- | --- |
| `kind` | `enum<EventKind>` | What happened. |
| `data` | `bytes` | The bytes of a message that arrived, which stay valid while the callback runs. |
| `message` | `enum<WebSocketConnection.MessageKind>` | Whether a message that arrived is text or binary. |
| `code` | `i32` | The status that a closed connection ended with. |
| `text` | `string` | The subprotocol of an opened connection, the reason of a closed one or the sentence of a failure, which stays valid while the callback runs. |

### `haylen.platform.PeerConnections`

A singleton service. The WebRTC connections of a platform, each one between this device and one other player, with three data channels: one that delivers every message once and in order, one that delivers every message once in any order and one that delivers a message at most once. Both sides make the channels themselves, so neither announces them to the other. The WebRTC sessions of the engine connect through it, and the app carries the signals of each connection to the other side, such as through its server. The runtime of the web provides it with the WebRTC of the browser, the plugin `haylen.net.webrtc` of the engine provides it on the other platforms, and a port brings its own. The C++ layer calls it through `platform::PeerConnectionsClient` and implements it through `platform::PeerConnectionsProvider`.

Without a provider: This platform has no WebRTC connections, so the WebRTC sessions of the engine cannot connect.

In Lua: the module `haylen.net` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `open(configuration: string, events: callback<Event>)` | `object<PeerConnection>` | `frame` | `failed`, `unsupported` | Makes a connection with the configuration of its network, which starts once `offer` asks it to on one side and the first signal of that side reaches the other, and reports what happens to it through the callback on the frame thread until it closes or the one who opened it releases it. |

#### The enum `PeerConnections.EventKind` of platform

What happened to a connection.

| Value | Description |
| --- | --- |
| `signal` | The connection has a signal for the other side, a description of the session or a candidate of its network, which the app carries to the other side as it is. |
| `opened` | Every channel of the connection opened. |
| `received` | A message of the other side arrived whole on a channel. |
| `measured` | The connection measured the time of a round trip to the other side. |
| `failed` | The connection failed, which a closed event follows. |
| `closed` | The connection ended, after which it reports nothing more. |

#### The struct `PeerConnections.Event` of platform

What happened to a connection, with what it carries.

| Field | Type | Description |
| --- | --- | --- |
| `kind` | `enum<EventKind>` | What happened. |
| `channel` | `enum<PeerConnection.Channel>` | The channel that a message arrived on. |
| `data` | `bytes` | The bytes of a message that arrived, which stay valid while the callback runs. |
| `roundTrip` | `f64` | The seconds of a round trip that the connection measured. |
| `text` | `string` | The signal for the other side or the sentence of a failure, which stays valid while the callback runs. |

### `haylen.platform.WebTransports`

A singleton service. The WebTransport client of a platform, whose connections reach a server over HTTP/3, each one a session with any number of streams, which either side opens, and with datagrams. The WebTransport connections and sessions of the engine connect through it. The runtime of the web provides it with the WebTransport of the browser, the plugin `haylen.net.quic` of the engine provides it over QUIC on the other platforms, and a port brings its own. The C++ layer calls it through `platform::WebTransportsClient` and implements it through `platform::WebTransportsProvider`.

Without a provider: This platform has no WebTransport client, so the WebTransport connections of the engine cannot connect.

In Lua: the module `haylen.net` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `open(request: struct<Request>, events: callback<Event>)` | `object<WebTransportConnection>` | `frame` | `failed`, `unsupported` | Opens a session and reports what happens to it through the callback on the frame thread until it closes or the one who opened it releases it. |

#### The enum `WebTransports.EventKind` of platform

What happened to a connection.

| Value | Description |
| --- | --- |
| `opened` | The session is ready, so the connection opens streams and sends datagrams. |
| `streamOpened` | The server opened a stream, which the events of its bytes follow. |
| `received` | Bytes of the server arrived on a stream, in order and in pieces of any size. |
| `finished` | The server ended its writing on a stream, whose bytes all arrived. |
| `reset` | The server gave up its writing on a stream with an application error code, so the bytes that did not arrive yet never do. |
| `stopped` | The server reads a stream no longer, with an application error code, so the bytes written on it from then on are dropped. |
| `datagram` | A datagram of the server arrived whole. |
| `measured` | The connection measured the time of a round trip to the server. |
| `failed` | The connection failed, which a closed event follows. |
| `closed` | The session ended, after which the connection reports nothing more. |

#### The struct `WebTransports.Event` of platform

What happened to a connection, with what it carries.

| Field | Type | Description |
| --- | --- | --- |
| `kind` | `enum<EventKind>` | What happened. |
| `stream` | `i64` | The ID of the stream of an event of a stream. |
| `bidirectional` | `bool` | Whether this side writes on a stream that the server opened too, or only reads it. |
| `code` | `u32` | The application error code of a stream that the server reset or stopped, or of a session that the server closed, or 0 for one that ended without a code. |
| `data` | `bytes` | The bytes that arrived, which stay valid while the callback runs. |
| `maxDatagramSize` | `u32` | The most bytes that one datagram of an opened connection holds. |
| `roundTrip` | `f64` | The seconds of a round trip that the connection measured. |
| `text` | `string` | The reason of the server for a closed session or the sentence of a failure, which stays valid while the callback runs. |

#### The struct `WebTransports.Header` of platform

A header that the request of a session carries, such as an authorization.

| Field | Type | Description |
| --- | --- | --- |
| `name` | `string` | The name in lowercase. |
| `value` | `string` | The value. |

#### The struct `WebTransports.Request` of platform

The session to open.

| Field | Type | Description |
| --- | --- | --- |
| `url` | `string` | The `https://` address of the server. |
| `headers` | `list<struct<Header>>` | The headers that the request carries besides its own, which a platform that cannot send any, such as the page of a browser, refuses with `unsupported`. |
| `serverCertificateHashes` | `list<string>` | The SHA-256 hashes of the certificates in hexadecimal that the connection trusts without a certificate authority, such as the one of a server for development, or none. |

### `haylen.platform.NativeViews`

A singleton service. The native views that a GUI shows inside its `nativeView` nodes, each one a view of a plugin that the platform places where the node lies, under or over the rest of the GUI, and that follows the node in its layout, scroll, clip, opacity and transform through the frames that the engine sends it once per frame on the frame thread. The platform makes each view through the factory that the plugin added for its name, and a view that the platform cannot show in the mode of its node fails with the reason. The C++ layer calls it through `platform::NativeViewsClient` and implements it through `platform::NativeViewsProvider`.

Without a provider: This platform shows no native views inside a GUI, so every `nativeView` node shows its placeholder.

In Lua: the module `haylen.ui` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `getStacking()` | `enum<Stacking>` | `frame` | None | Returns how the platform stacks the native views of the window of the app and of the windows of its outputs, which stays the same while the window of the app lives. |
| `openOverlay(output: u32)` | `object<NativeOverlay>` | `frame` | `failed`, `unsupported` | Opens an overlay for the `overlays` stacking in the window of the app or of an output, which shows once its first frame arrives. |
| `create(events: callback<Event>, options: struct<Options>)` | `object<NativeView>` | `frame` | `failed`, `unsupported` | Makes a view of a plugin and reports what happens to it through the callback on the frame thread until the one who made it releases it. The view shows once its first frame arrives. |

#### The enum `NativeViews.Mode` of platform

How the platform shows a view among the content of the GUI.

| Value | Description |
| --- | --- |
| `layered` | The view lies in the window between the canvas of the content under it and the canvases of the content over it. |
| `texture` | The platform renders the view into the frames of a video stream that the GUI draws with every style and effect of the node. |
| `stream` | The plugin pushes the frames of the view into a video stream that the GUI draws with every style and effect of the node. |

#### The enum `NativeViews.Interaction` of platform

Who takes the pointer over a view.

| Value | Description |
| --- | --- |
| `cooperative` | The view takes taps and clicks, and a drag that scrolls an area of the GUI around it goes to the GUI. |
| `nativeFirst` | The view takes every pointer that lands on it. |
| `none` | The view takes no pointer, so the GUI under it does. |

#### The enum `NativeViews.Stacking` of platform

How the platform stacks the native views of the window with the content of the GUI.

| Value | Description |
| --- | --- |
| `overlays` | The views lie over the canvas of the window, and the content that the GUI draws over a view goes into an overlay of `openOverlay` right over it. |
| `above` | The views lie over everything that the GUI draws, so no content of the GUI shows over them and every pointer over them goes to them. |
| `cutouts` | The views lie under the canvas of the window, and the GUI erases the shape of each view from what it drew under the view, so the content of the GUI over a view draws over it while the content under a view never shows through its transparent pixels. The engine erases nothing from the canvas of an output, so with this stacking a view of the `layered` mode fails on an output. |

#### The enum `NativeViews.EventKind` of platform

What a view tells the engine.

| Value | Description |
| --- | --- |
| `ready` | The view shows its content, and a view of the `texture` or the `stream` mode names in `name` the video stream of its plugin that holds its frames. |
| `failed` | The view failed, such as a plugin that added no view of the name, with the sentence that says why. |
| `preferredSize` | The view measured the size its content prefers, which a node that fits its content takes. |
| `focused` | The view took the focus of the keyboard. |
| `blurred` | The view lost the focus of the keyboard. |
| `focusNext` | The focus of the keyboard left the view forward past its last control, such as with Tab, so the focus of the GUI moves on to the control after its node. |
| `focusPrevious` | The focus of the keyboard left the view backward past its first control, such as with Shift and Tab, so the focus of the GUI moves back to the control before its node. |
| `plugin` | The plugin sent an event of its own, with its name and its JSON. |

#### The struct `NativeViews.Options` of platform

What a node asks the platform to show.

| Field | Type | Description |
| --- | --- | --- |
| `id` | `u64` | The number of the view, which the calls of the bridge to the plugin name it by. |
| `plugin` | `string` | The id of the plugin that brings the view. |
| `view` | `string` | The name of the view among the views of the plugin. |
| `params` | `string` | The parameters of the view as a JSON object. |
| `mode` | `enum<Mode>` | How the platform shows the view. |
| `interaction` | `enum<Interaction>` | Who takes the pointer over the view. |
| `focusable` | `bool` | Whether the view takes the focus of the keyboard. |
| `output` | `u32` | The output whose window shows the view, from `haylen.platform.Outputs`, or 0 for the window of the app. The frames of a view on an output lie in the framebuffer pixels of the window of the output, which its render target fills. |

#### The struct `NativeViews.Event` of platform

What a view tells the engine, with what it carries.

| Field | Type | Description |
| --- | --- | --- |
| `kind` | `enum<EventKind>` | What happened. |
| `size` | `vec2` | The size that the content of the view prefers, in framebuffer pixels. |
| `name` | `string` | The name of an event of the plugin, or for `ready` of a view of the `texture` or the `stream` mode the name of the video stream of the plugin that holds its frames, which stays valid while the callback runs. Video streams last as long as the process, so a platform names the stream of a new view after one that a released view no longer uses. |
| `data` | `string` | The JSON of an event of the plugin, which stays valid while the callback runs. |
| `text` | `string` | The sentence of a failure, which stays valid while the callback runs. |

### `haylen.platform.TurnScreen`

A singleton service. The screen that asks the person to turn the device, on a platform whose system may turn and resize the window of an app with the device and the person, whatever orientations the app takes, as iPadOS always does and Android does on large screens. While the system leaves the shape of the window free, the engine fits the design of an app of one orientation into a window of the other shape, and covers the window with this screen while such a window fills its screen, where only turning the device gives the app its shape. The C++ layer calls it through `platform::TurnScreenClient` and implements it through `platform::TurnScreenProvider`.

Without a provider: The windows of this platform take the orientations of the app, as the windows of phones do, so the person never turns the device to give a window the shape of the app.

In Lua: The engine shows the turn screen of the platform by itself while the window of an app of one orientation takes the other shape, and scripts read the orientation and the shape of the window through `haylen.window`.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `isWindowShapeFree()` | `bool` | `frame` | None | Answers whether the system leaves the shape of the window free now, which may change while the app runs, such as when a foldable device opens its large screen. |
| `isWindowFillingScreen()` | `bool` | `frame` | None | Answers whether the window covers its whole screen, so the person gives it another shape only by turning the device. |
| `show(request: struct<Request>)` | Nothing | `frame` | `unsupported` | Covers the window with the screen, which takes the input of the pointer and the touches until it hides, or replaces what it shows. |
| `hide()` | Nothing | `frame` | None | Removes the screen from the window. |

#### The enum `TurnScreen.Orientation` of platform

The orientation that the person turns the device to.

| Value | Description |
| --- | --- |
| `landscape` | The device lies on its long side. |
| `portrait` | The device stands upright. |

#### The struct `TurnScreen.Request` of platform

What the screen shows.

| Field | Type | Description |
| --- | --- | --- |
| `orientation` | `enum<Orientation>` | The orientation of the app, which the person turns the device to. |
| `background` | `color` | The background of the splash of the app. |
| `darkBackground` | `color` | The background while the system uses dark colors, which is the background for an app without one of its own. |

### `haylen.platform.WindowSize`

A singleton service. The size of a window that the app may ask for on a platform without a desktop to place it on, such as a window of visionOS in the space around the person. The C++ layer calls it through `platform::WindowSizeClient` and implements it through `platform::WindowSizeProvider`.

Without a provider: The window of this platform fills its screen and keeps its size, or a desktop places it, so the app asks for no size of its own.

In Lua: the module `haylen.window` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `requestSize(points: vec2)` | Nothing | `frame` | None | Asks the system for the size of the window, which the system may change within its own limits. The window reports the size it took as it resizes. |

### `haylen.platform.WindowRequests`

A singleton service. The requests that owners other than the app make of the window that the app shares with them, such as a video player that keeps the screen on, a capture that locks the orientation or a tool that shows a cursor of its own. Each resource combines the value of the app with the requests by a written rule: the screen stays on while any request asks for it, the frame rate is the fastest that the app or a request asks for, where 0 is the fastest, and the newest request that lasts decides fullscreen, the mode of the mouse, the cursor, the orientation lock and the status bar. The window takes the value of the app back once no request of a resource lasts, and a call of the app that a request holds answers `denied`. The engine provides it for the window of every app. The C++ layer calls it through `platform::WindowRequestsClient` and implements it through `platform::WindowRequestsProvider`.

In Lua: Scripts add their requests through the functions `addFullscreen`, `addMouseMode`, `addCursor`, `addOrientationLock`, `addStatusBar`, `addKeepScreenOn` and `addFrameRate` of `haylen.window`, which reach the same requests of the window with the owners of Lua.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `addFullscreen(request: struct<FullscreenRequest>, answer: callback<Answer>)` | `handle<Request>` | `frame` | `invalid`, `stale`, `unsupported` | Adds a request of fullscreen, and answers once on the frame thread, during the call or at a later frame, with `granted` once the window applied what the requests combine to, or with the state and the sentence that say why it did not, such as a browser that goes fullscreen only shortly after an input of the person. |
| `addMouseMode(request: struct<MouseModeRequest>, answer: callback<Answer>)` | `handle<Request>` | `frame` | `invalid`, `stale`, `unsupported` | Adds a request of a mode of the mouse, and answers like `addFullscreen`, with `unsupported` and the sentence that says why for a mode that the platform cannot keep, such as a phone without a pointer that an app controls. |
| `addCursor(request: struct<CursorRequest>)` | `handle<Request>` | `frame` | `invalid`, `stale`, `unsupported` | Adds a request of the cursor over the window, which shows at once. |
| `addOrientationLock(request: struct<OrientationLockRequest>, answer: callback<Answer>)` | `handle<Request>` | `frame` | `invalid`, `stale`, `unsupported` | Adds a request of an orientation lock, and answers like `addFullscreen`, with `granted` once the window turned to an orientation of the lock, or with `unsupported` and the sentence that says why where the system keeps the orientation of the window itself. |
| `addStatusBar(request: struct<StatusBarRequest>)` | `handle<Request>` | `frame` | `invalid`, `stale`, `unsupported` | Adds a request of how the status bar shows, which applies at once where the platform has a status bar. |
| `addKeepScreenOn(request: struct<KeepScreenOnRequest>, answer: callback<Answer>)` | `handle<Request>` | `frame` | `invalid`, `stale`, `unsupported` | Adds a request that keeps the screen on, and answers like `addFullscreen`, with `denied` where a browser refuses its wake lock, such as for a page that hides. |
| `addFrameRate(request: struct<FrameRateRequest>)` | `handle<Request>` | `frame` | `invalid`, `stale`, `unsupported` | Adds a request of a frame rate, which the window runs at from the next frame while no faster rate is asked for. |
| `remove(request: handle<Request>)` | Nothing | `frame` | `stale` | Removes a request before its owner ends, and applies at once what the requests that remain and the app combine to. |

#### The struct `WindowRequests.FullscreenRequest` of platform

A request of fullscreen on or off, at the mode that the desktop runs in.

| Field | Type | Description |
| --- | --- | --- |
| `owner` | `owner` | The owner whose end ends the request, or 0 for a request that lasts until it is removed. |
| `fullscreen` | `bool` | Whether the window covers its display. |

#### The struct `WindowRequests.MouseModeRequest` of platform

A request of a mode of the mouse.

| Field | Type | Description |
| --- | --- | --- |
| `owner` | `owner` | The owner whose end ends the request, or 0 for a request that lasts until it is removed. |
| `mode` | `enum<Window.MouseMode>` | The mode. |
| `raw` | `bool` | Whether the mode `locked` reports the counts of the device without the acceleration of the system, which only the mode `locked` takes. |

#### The struct `WindowRequests.CursorRequest` of platform

A request of the cursor over the window.

| Field | Type | Description |
| --- | --- | --- |
| `owner` | `owner` | The owner whose end ends the request, or 0 for a request that lasts until it is removed. |
| `cursor` | `enum<Window.Cursor>` | The cursor. |

#### The struct `WindowRequests.OrientationLockRequest` of platform

A request of a lock of the orientation of the screen.

| Field | Type | Description |
| --- | --- | --- |
| `owner` | `owner` | The owner whose end ends the request, or 0 for a request that lasts until it is removed. |
| `orientation` | `enum<DeviceScreen.Orientation>` | The orientations that the screen keeps, or `any` to let it turn freely while the request lasts. |

#### The struct `WindowRequests.StatusBarRequest` of platform

A request of how the status bar shows.

| Field | Type | Description |
| --- | --- | --- |
| `owner` | `owner` | The owner whose end ends the request, or 0 for a request that lasts until it is removed. |
| `statusBar` | `enum<DeviceScreen.StatusBar>` | How the status bar shows. |

#### The struct `WindowRequests.KeepScreenOnRequest` of platform

A request that keeps the screen on and its saver away while the app shows.

| Field | Type | Description |
| --- | --- | --- |
| `owner` | `owner` | The owner whose end ends the request, or 0 for a request that lasts until it is removed. |

#### The struct `WindowRequests.FrameRateRequest` of platform

A request of a frame rate.

| Field | Type | Description |
| --- | --- | --- |
| `owner` | `owner` | The owner whose end ends the request, or 0 for a request that lasts until it is removed. |
| `framesPerSecond` | `i32` | The frames per second, from 0 for a frame at every refresh of the display up to 1000. |

### `haylen.platform.Links`

A singleton service. The links of a platform that starts a new process of the app for every link, as Windows and Linux do, whose new process hands its link to the instance of the app that runs. The C++ layer calls it through `platform::LinksClient` and implements it through `platform::LinksProvider`.

Without a provider: This platform hands the links that open the app to the app that runs, so no process of the app forwards a link.

In Lua: The runtime of the platform hands the link of a new process to the instance that runs before any script hears it, and scripts hear every link as the event `linkOpened` of `haylen.events`.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `forward(identifier: string, url: string)` | `bool` | `frame` | None | Hands a link to the instance of the app that runs already, so the new process ends once the instance took it. |
| `listen(identifier: string)` | Nothing | `frame` | `failed`, `unsupported` | Takes the links that later processes of the app forward, for as long as the process runs, and hands each one to the app that runs. |

### `haylen.platform.SystemFonts`

A singleton service. The fonts of the system, which draw the characters that no font of the app holds, as the platform hands them to apps. The C++ layer calls it through `platform::SystemFontsClient` and implements it through `platform::SystemFontsProvider`.

Without a provider: This platform hands no font of the system to apps, so a character that no font of the app holds draws without a glyph.

In Lua: The fonts of the system are read on the threads of the workers, where Lua never runs, and scripts reach them through the font families of `haylen.text`.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `find(codePoint: u32)` | `struct<Face>` | `worker` | None | Finds the face of the system that draws a character, which needs no face that holds bitmaps alone. |
| `read(face: struct<Face>)` | `bytes` | `worker` | `failed`, `unsupported` | Reads the font file of a face that `find` found. |

#### The struct `SystemFonts.Face` of platform

A face of a font of the system.

| Field | Type | Description |
| --- | --- | --- |
| `name` | `string` | The name of the face, which tells one face from another. |
| `file` | `string` | The path of the font file, or an empty text where the system reads the face by its name. |
| `index` | `u32` | The index of the face in its font file. |

### `haylen.platform.System`

A singleton service. What the platform is and what the device and its operating system are, which the runtime of every platform provides. The C++ layer calls it through `platform::SystemClient` and implements it through `platform::SystemProvider`.

In Lua: the module `haylen.system` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `getName()` | `string` | `any` | None | Answers the name of the platform, which `haylen.platform` reports, such as `macos` or the platform of a port. |
| `getInfo()` | `struct<Info>` | `any` | `failed` | Answers what the device and its operating system are, which the platform reads once in the process. The engine adds the processor architecture of its build and the name of the GPU of its graphics device. |
| `hasPointerDevice()` | `bool` | `frame` | None | Answers whether the device has a mouse or a touch screen, which TVs and consoles lack. |
| `hasKeyRepeats()` | `bool` | `frame` | None | Answers whether the keyboard of the platform repeats a held key as presses that are repeats, at the delay and the rate of the settings of the system. |

#### The enum `System.Os` of platform

The operating system, where `port` is the system of the platform of a port of the engine, which the name of the platform tells apart.

| Value | Description |
| --- | --- |
| `macOs` | The system of Macs. |
| `windows` | The system of Windows computers. |
| `linux` | A Linux system. |
| `ios` | The system of iPhones, which the apps of iPhones and iPads also report on Macs and on visionOS. |
| `ipadOs` | The system of iPads. |
| `tvOs` | The system of Apple TVs. |
| `android` | The system of Android devices. |
| `web` | A web browser. |
| `port` | The system of a port of the engine. |

#### The enum `System.DeviceKind` of platform

What kind of device runs the app.

| Value | Description |
| --- | --- |
| `desktop` | A desktop or a laptop computer. |
| `phone` | A phone. |
| `tablet` | A tablet. |
| `tv` | A TV or a console on a TV. |
| `watch` | A watch. |
| `car` | A car that runs the app itself. |
| `browser` | A web browser, whose device the page does not know. |

#### The struct `System.Info` of platform

What the device and its operating system are. A text that the platform does not know stays empty and a number stays 0, so nothing is guessed.

| Field | Type | Description |
| --- | --- | --- |
| `os` | `enum<Os>` | The operating system. |
| `osVersion` | `string` | The version of the operating system. |
| `deviceModel` | `string` | The model of the device. |
| `manufacturer` | `string` | The maker of the device. |
| `deviceKind` | `enum<DeviceKind>` | What kind of device it is. |
| `cpuName` | `string` | The name of the processor. |
| `cpuCores` | `u32` | The cores of the processor. |
| `memoryBytes` | `u64` | The total memory of the device. |

### `haylen.platform.UserData`

A singleton service. The folders where the platform keeps the files of each app, which the runtime of every platform provides and the storage of the engine reads and writes. The C++ layer calls it through `platform::UserDataClient` and implements it through `platform::UserDataProvider`.

In Lua: the module `haylen.storage` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `getDirectory(identifier: string)` | `string` | `frame` | `failed` | Answers the folder of the user data of an app. |
| `getCacheDirectory(identifier: string)` | `string` | `frame` | `failed` | Answers the folder of the files of an app that the engine can make again, such as the pipelines that the GPU driver compiled, which the platform keeps out of its backups and may delete while the app does not run. |
| `persist()` | Nothing | `any` | `failed` | Commits the user data where the platform saves it only on request, such as the database of a browser, and does nothing where every write is saved. |
| `getRefusal()` | `string` | `frame` | `failed` | Answers why the apps cannot use their user data now, such as a web page whose user data another tab of the site holds. The storage of an app that starts then refuses every call with it. |

### `haylen.platform.SystemState`

A singleton service. What the system tells the engine whenever it changes, which the runtime of every platform reports from any thread and the engine reads on the frame thread: the theme, the battery, the power saving mode, the thermal state, the time zone, the languages of the person and the accessibility settings, which belong to the process so every app that starts reads the last report, and the memory warnings, the links that open the app and the actions of the screen reader. The plugin of the runtime provides it. The C++ layer calls it through `platform::SystemStateClient` and implements it through `platform::SystemStateProvider`.

In Lua: the module `haylen.system` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `setTheme(theme: enum<Theme>)` | Nothing | `any` | None | Reports the theme. |
| `setBattery(battery: struct<Battery>)` | Nothing | `any` | `unsupported` | Reports the battery. |
| `setPowerSaving(mode: enum<PowerSaving>)` | Nothing | `any` | None | Reports the power saving mode. |
| `setThermalState(state: enum<ThermalState>)` | Nothing | `any` | None | Reports the thermal state. |
| `setTimeZone(zone: string)` | Nothing | `any` | `failed` | Reports the time zone. |
| `setLanguages(languages: struct<Languages>)` | Nothing | `any` | `failed`, `unsupported` | Reports the languages the person prefers. A text that is no language tag is left out with a warning, and the canonical form of each tag stays once. |
| `setAccessibilitySettings(settings: struct<AccessibilitySettings>)` | Nothing | `any` | `invalid`, `unsupported` | Reports the accessibility settings. |
| `raiseMemoryWarning(level: enum<MemoryLevel>)` | Nothing | `any` | None | Tells that the device runs short of memory, which the app hears at its next frame. |
| `receiveLink(url: string)` | Nothing | `any` | `failed` | Hands over a link that opened the app or reached it while it runs, which the app hears as `linkOpened`. |
| `performAccessibility(action: struct<AccessibilityAction>)` | Nothing | `any` | `failed`, `unsupported` | Hands over an action of the screen reader, which the interface of the app takes at its next frame. |
| `getRevision()` | `u64` | `frame` | None | Answers a number that grows with every report that changes the theme, the battery, the power saving mode, the thermal state, the time zone, the languages or the accessibility settings, so the engine reads them again only when it grew. |
| `getTheme()` | `enum<Theme>` | `frame` | None | Answers the theme as the platform last reported it, light before any report. |
| `getBattery()` | `struct<Battery>` | `frame` | None | Answers the battery as the platform last reported it. |
| `getPowerSaving()` | `enum<PowerSaving>` | `frame` | None | Answers the power saving mode as the platform last reported it. |
| `getThermalState()` | `enum<ThermalState>` | `frame` | None | Answers the thermal state as the platform last reported it. |
| `getTimeZone()` | `string` | `frame` | `failed` | Answers the time zone as the platform last reported it. |
| `getLanguages()` | `struct<Languages>` | `frame` | `failed` | Answers the languages the person prefers as the platform last reported them. |
| `getAccessibilitySettings()` | `struct<AccessibilitySettings>` | `frame` | `failed` | Answers the accessibility settings as the platform last reported them. |

#### The enum `SystemState.Theme` of platform

Whether the system shows light or dark colors.

| Value | Description |
| --- | --- |
| `light` | Light colors. |
| `dark` | Dark colors. |

#### The enum `SystemState.BatteryState` of platform

What the battery does.

| Value | Description |
| --- | --- |
| `unknown` | The platform does not tell it. |
| `charging` | The battery charges. |
| `discharging` | The device runs on the battery. |
| `full` | The battery is full while the device is plugged in. |
| `none` | The device has no battery. |

#### The enum `SystemState.PowerSaving` of platform

Whether the person turned the power saving mode of the system on.

| Value | Description |
| --- | --- |
| `unknown` | The platform does not tell it. |
| `off` | The mode is off. |
| `on` | The mode is on, so the app does less to save the battery. |

#### The enum `SystemState.ThermalState` of platform

How hot the device runs as the system judges it, where the system slows the device down to cool it.

| Value | Description |
| --- | --- |
| `unknown` | The platform does not tell it. |
| `nominal` | The device runs cool. |
| `fair` | The device runs warm. |
| `serious` | The system slows the device down. |
| `critical` | The system slows the device down hard and may close the app. |

#### The enum `SystemState.MemoryLevel` of platform

How short of memory the device runs.

| Value | Description |
| --- | --- |
| `warning` | The app should free what it can build again. |
| `critical` | The system may end the app unless it frees memory now. |

#### The enum `SystemState.ColorRole` of platform

A color that forced colors set, the order of the colors of `AccessibilitySettings.colors`.

| Value | Description |
| --- | --- |
| `canvas` | The background of the app. |
| `canvasText` | The text on the background. |
| `linkText` | The text of links. |
| `grayText` | The text of what is disabled. |
| `highlight` | The background of what is selected. |
| `highlightText` | The text of what is selected. |
| `buttonFace` | The background of buttons. |
| `buttonText` | The text of buttons. |

#### The struct `SystemState.Battery` of platform

The battery of the device.

| Field | Type | Description |
| --- | --- | --- |
| `state` | `enum<BatteryState>` | What the battery does. |
| `charging` | `bool` | Whether the battery charges. |
| `hasLevel` | `bool` | Whether the platform tells the charge. |
| `level` | `f32` | The charge from 0 to 1, while `hasLevel` is set. |

#### The struct `SystemState.Languages` of platform

The languages the person prefers.

| Field | Type | Description |
| --- | --- | --- |
| `tags` | `list<string>` | The tags of BCP 47 of the languages, most preferred first, in any case and with either separator. |

#### The struct `SystemState.AccessibilitySettings` of platform

The accessibility settings of the system, where a platform that has no such setting reports its default.

| Field | Type | Description |
| --- | --- | --- |
| `textScale` | `f32` | How much larger the system draws body text than its normal size, where 1 is the normal size. |
| `textSizes` | `list<f32>` | How large the system draws text of each family, as the sizes in points that text of the sample sizes of the engine takes, one row of the 12 samples for each of the 6 families display, headline, title, body, label and caption, or no size where the system grows text of every size by the text scale alike. |
| `reducedMotion` | `bool` | Whether the person asked for less motion. |
| `highContrast` | `bool` | Whether the person asked for higher contrast. |
| `reducedTransparency` | `bool` | Whether the person asked for less transparency. |
| `screenReader` | `bool` | Whether a screen reader runs. |
| `colors` | `list<color>` | The colors that the system forces on every app while forced colors are on, one for each value of `ColorRole` in its order, or no color while they are off. |

#### The struct `SystemState.AccessibilityAction` of platform

An action of the screen reader on an element of the tree that the service `Accessibility` took.

| Field | Type | Description |
| --- | --- | --- |
| `element` | `u64` | The id of the element. |
| `action` | `enum<Accessibility.Action>` | The action. |
| `selectionStart` | `u32` | The first grapheme of the selection that the action `setSelection` makes. |
| `selectionEnd` | `u32` | The grapheme after the selection that the action `setSelection` makes. |
| `text` | `string` | The text that the action `replaceText` puts in the field. |

### `haylen.platform.CrashReports`

A singleton service. The native crashes of the process, which the runtime of the platform catches into a small JSON report that the next start of the app reads. A report holds the reason of the crash and the context that the frame thread published last, and the crash then goes on to the handler that was there before, so the crash reporters of the system and of plugins still see the real crash. The C++ layer calls it through `platform::CrashReportsClient` and implements it through `platform::CrashReportsProvider`.

Without a provider: This platform catches no native crash for the app, such as a web page, whose browser ends a failing module itself.

In Lua: the module `haylen.debug` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `setReport(path: string)` | Nothing | `frame` | `invalid`, `unsupported` | Points the reports at the file of the app that plays, replacing the file of an earlier app of the process. |
| `getContextRoom()` | `u64` | `frame` | None | Answers the size of the largest context that a report keeps, which the handlers set aside before any crash. |
| `setContext(json: string)` | Nothing | `frame` | None | Publishes the JSON object that a report carries as its context, or an empty object in its place for a context larger than the room of `getContextRoom`. |

### `haylen.platform.Displays`

A singleton service. The displays that plugins add to the displays of the engine, such as the car display of CarPlay or of Android Auto. A display of a plugin is listed and published like a display of the system, the app opens an output on it, and its input reaches the input of the engine with the id of the display. The displays of a plugin last for the whole process until the plugin removes them. The C++ layer calls it through `platform::DisplaysClient` and implements it through `platform::DisplaysProvider`.

In Lua: the module `haylen.display` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `add(description: struct<Description>)` | Nothing | `frame` | `invalid`, `unsupported` | Adds a display, which the engine lists and publishes as connected in its next frame. |
| `update(description: struct<Description>)` | Nothing | `frame` | `invalid`, `notFound`, `unsupported` | Changes what a display tells, such as its size, its work area or its appearance, which the engine publishes as changed in its next frame. |
| `setPresence(id: string, presence: enum<Presence>)` | Nothing | `frame` | `notFound` | Tells whether a display shows the app now. |
| `postInput(id: string, input: struct<Input>)` | Nothing | `frame` | `invalid`, `notFound`, `unsupported` | Hands the engine an input that a display received, which reaches the input of the engine in its next frame. |
| `remove(id: string)` | Nothing | `frame` | None | Removes a display, which ends its output as `disconnected` in the next frame of the engine. |

#### The enum `Displays.Appearance` of platform

Whether a display shows light or dark colors.

| Value | Description |
| --- | --- |
| `unspecified` | The display does not tell. |
| `light` | The display shows light colors. |
| `dark` | The display shows dark colors, such as the night mode of a car. |

#### The enum `Displays.SurfaceKind` of platform

What the native handle of the surface of a display is.

| Value | Description |
| --- | --- |
| `metalLayer` | A `CAMetalLayer` on Apple platforms. |
| `androidWindow` | An `ANativeWindow` on Android. |

#### The enum `Displays.Presence` of platform

Whether a display shows the app now.

| Value | Description |
| --- | --- |
| `foreground` | The display shows the app, which keeps running its frames, also while the window of the app is in the background. |
| `background` | The display holds its surface back, so its output hides. |

#### The enum `Displays.InputKind` of platform

The kind of an input that a display received.

| Value | Description |
| --- | --- |
| `scroll` | A scroll or a pan, such as a pan of the map of a car display. |
| `keyDown` | A key that went down, such as a direction or the select of a knob. |
| `keyUp` | A key that went up. |

#### The enum `Displays.ScrollPhase` of platform

The phase of the gesture that a precise scroll belongs to.

| Value | Description |
| --- | --- |
| `none` | The scroll belongs to no gesture, such as a step of a wheel. |
| `began` | The gesture began. |
| `changed` | The gesture moved. |
| `ended` | The gesture ended. |
| `momentum` | The system moves on after the gesture ended. |

#### The struct `Displays.Description` of platform

What a display tells, with the surface that the engine draws its output into.

| Field | Type | Description |
| --- | --- | --- |
| `id` | `string` | The id of the display, which starts with the id of the plugin and a dot, such as `maps.car`. |
| `plugin` | `string` | The id of the plugin that provides the display. |
| `name` | `string` | The name of the display that people read. |
| `bounds` | `rect` | The whole display in its points, from its top left corner. |
| `workArea` | `rect` | The part of the display that nothing covers, in its points, such as the map of a car display without the panels that the system draws over it. |
| `scale` | `f32` | The pixels in a point of the display. |
| `refreshRate` | `f32` | The frames per second of the display, or 0 when the plugin does not know them. |
| `headroom` | `f32` | The brightest light that the display shows now as a multiple of the white of standard content, 1 for a display of standard range, or 0 when the plugin does not know it, which counts as 1. |
| `appearance` | `enum<Appearance>` | Whether the display shows light or dark colors. |
| `surfaceKind` | `enum<SurfaceKind>` | What the native handle of the surface is. |
| `surface` | `u64` | The native handle of the surface, which the plugin keeps alive until it removes the display. |

#### The struct `Displays.Input` of platform

An input that a display received, which reaches the input of the engine with the id of the display.

| Field | Type | Description |
| --- | --- | --- |
| `kind` | `enum<InputKind>` | The kind of the input. |
| `position` | `vec2` | Where the input happened, in the points of the display. |
| `scroll` | `vec2` | How far a scroll moves, in points for a precise scroll and in steps of a wheel otherwise, with positive values for scrolling up and to the left, as the content follows a finger that moves down and to the right. |
| `precise` | `bool` | Whether the scroll is in points, as a pan of a finger or of a knob is. |
| `phase` | `enum<ScrollPhase>` | The phase of the gesture of a precise scroll. |
| `key` | `string` | The name of a key, such as `up`, `left` or `enter`, as the scripts name keys. |

### `haylen.platform.EventQueue`

A singleton service. The events of the window and of the player that the runtime of every platform hands the engine: keys, text, the mouse, touches, the edits of native text fields and what happens to the window and the app. Positions are in the pixels of the framebuffer. The engine provides it, and the runtime of every platform posts the events it receives from any thread. The C++ layer calls it through `platform::EventQueueClient` and implements it through `platform::EventQueueProvider`.

In Lua: The runtime of the platform posts the events of the window and of the player from any thread, where Lua never runs, and scripts hear them through `haylen.input`, `haylen.window` and `haylen.events`.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `post(event: struct<Event>)` | Nothing | `any` | `invalid`, `unsupported` | Queues an event, which the player handles at its next frame. |
| `handle(event: struct<Event>)` | Nothing | `frame` | `invalid`, `unsupported` | Hands an event to the player at once, or at its next frame while the debugger halts the app. |

#### The enum `EventQueue.Type` of platform

What happened.

| Value | Description |
| --- | --- |
| `keyDown` | A key went down, or repeats while it is held. |
| `keyUp` | A key went up. |
| `character` | A key typed a character outside a native text field. |
| `mouseDown` | A button of the mouse went down. |
| `mouseUp` | A button of the mouse went up. |
| `mouseMove` | The mouse moved. |
| `mouseScroll` | The wheel or a trackpad scrolled. |
| `mouseEnter` | The pointer entered the window. |
| `mouseLeave` | The pointer left the window. |
| `touchBegan` | Fingers touched the screen. |
| `touchMoved` | Fingers moved. |
| `touchEnded` | Fingers left the screen. |
| `touchCancelled` | The system took the touches over. |
| `resized` | The drawable of the window changed its size or its density. The engine resizes the GPU device to the surface of the window before the app hears it. |
| `suspended` | The app went to the background. |
| `resumed` | The app came back to the foreground. |
| `focusGained` | The window took the focus. |
| `focusLost` | The window lost the focus. |
| `quitRequested` | The person or the system asked the app to quit. |
| `lowMemory` | The device runs short of memory. |
| `textEdited` | A native text field changed its text, its selection or its composition. |
| `textAction` | A native text field ended its editing with an action. |
| `keyboardChanged` | The on-screen keyboard showed, hid or moved. |
| `networkChanged` | The device reached or lost the network. |
| `interruptionBegan` | The system interrupted the audio of the app, such as for a call. |
| `interruptionEnded` | The interruption ended. |
| `windowMoved` | The window moved on its desktop. |
| `displaysChanged` | A display connected, disconnected or changed. |
| `outputChanged` | An output of the app changed. |
| `audioServicesReset` | The audio services of the system restarted. |
| `windowAttached` | The app took a window. |
| `windowDetached` | The app lost its window, which a later event gives back. |
| `textCommand` | The person picked a command of the edit menu of the system. |
| `textAutofilled` | The system filled a field of a form with a value that it keeps, such as a saved password, whether or not the field was editing. |
| `rotary` | The rotary input of the device turned, such as the crown or the bezel of a watch. |

#### The enum `EventQueue.MouseButton` of platform

A button of the mouse.

| Value | Description |
| --- | --- |
| `left` | The left button. |
| `right` | The right button. |
| `middle` | The middle button. |

#### The enum `EventQueue.TextAction` of platform

How a native text field ended its editing.

| Value | Description |
| --- | --- |
| `submit` | The person submitted the text. |
| `next` | The person moved to the next field. |
| `cancel` | The person cancelled the editing. |
| `dismissed` | The keyboard closed without an action. |
| `previousChoice` | The person moved to the choice above in the list at the caret of a field that chooses. |
| `nextChoice` | The person moved to the choice below in the list at the caret of a field that chooses. |
| `choose` | The person accepted the chosen choice of the list at the caret of a field that chooses. |

#### The struct `EventQueue.Pen` of platform

What a pen reports besides its place, which a platform or a pen that does not report a value leaves at rest.

| Field | Type | Description |
| --- | --- | --- |
| `pressure` | `f32` | How hard the pen presses, from 0 to 1. |
| `tilt` | `vec2` | How far the top of the pen leans from upright toward the right and toward the bottom of the screen, in radians. |
| `rotation` | `f32` | How far the barrel of the pen turns clockwise from its rest, in radians from -pi to pi. |

#### The struct `EventQueue.TouchPoint` of platform

A finger on the screen, or a pen that touches it.

| Field | Type | Description |
| --- | --- | --- |
| `id` | `u64` | The id of the finger, the same while it touches. |
| `position` | `vec2` | Where the finger is. |
| `changed` | `bool` | Whether the event is about this finger. |
| `fromPen` | `bool` | Whether a pen touches the screen instead of a finger. |
| `pen` | `struct<Pen>` | What the pen reports. |

#### The struct `EventQueue.Event` of platform

An event, whose fields beyond `type` carry what its type tells.

| Field | Type | Description |
| --- | --- | --- |
| `type` | `enum<Type>` | What happened. |
| `key` | `string` | The name of the key of a key event, such as `space` or `a`, or an empty text for a key that the engine does not know. |
| `repeat` | `bool` | Whether a key event repeats a held key. |
| `typedOnScreen` | `bool` | Whether the plain on-screen keyboard typed the key. |
| `fromBackButton` | `bool` | Whether the back button of the platform pressed the key, which reaches the app as escape. |
| `shift` | `bool` | Whether a shift key is held. |
| `control` | `bool` | Whether a control key is held. |
| `alt` | `bool` | Whether an alt or option key is held. |
| `super` | `bool` | Whether the command key of Apple keyboards, or the key of the system on others, is held. |
| `character` | `u32` | The code point that a `character` event typed. |
| `mouseButton` | `enum<MouseButton>` | The button of a mouse button event. |
| `fromTouch` | `bool` | Whether a finger drives the mouse event. |
| `fromPen` | `bool` | Whether a pen that hovers above the screen without touching it drives the mouse event. |
| `pen` | `struct<Pen>` | What the pen of the mouse event reports. |
| `position` | `vec2` | Where the pointer is. |
| `delta` | `vec2` | How far the pointer moved. |
| `rawDelta` | `vec2` | How far a locked mouse moved in the counts of the device, without the acceleration of the system, while the mode `locked` holds it with `raw`, or zero. |
| `scroll` | `vec2` | How far a scroll moves, with positive values for scrolling up and to the left, in points of the screen while `preciseScroll` is set and in steps of a wheel otherwise. |
| `preciseScroll` | `bool` | Whether a precise device, such as a trackpad, scrolls. |
| `scrollPhase` | `enum<Displays.ScrollPhase>` | The phase of the gesture of the scroll. |
| `rotation` | `f32` | How far a rotary input turned, in steps of the device, positive clockwise. |
| `touches` | `list<struct<TouchPoint>>` | The fingers on the screen of a touch event, at most 10. |
| `field` | `u64` | The text field of a text event. |
| `revision` | `u64` | The revision of the text of the field that a `textEdited` event reports. |
| `text` | `string` | The text of the field that a `textEdited` event reports, or the whole value that a `textAutofilled` event gives the field. |
| `selectionStart` | `i32` | The start of the selection of the field, in bytes of the text. |
| `selectionEnd` | `i32` | The end of the selection of the field, in bytes of the text. |
| `compositionStart` | `i32` | The start of the text that an input method composes, or -1 without one. |
| `compositionEnd` | `i32` | The end of the text that an input method composes, or -1 without one. |
| `textAction` | `enum<TextAction>` | The action of a `textAction` event. |
| `textCommand` | `enum<TextInput.EditCommand>` | The command of a `textCommand` event. |
| `keyboardFrame` | `rect` | The area that the on-screen keyboard covers, which is empty while it is hidden. |
| `online` | `bool` | Whether the device reaches the network, as `networkChanged` reports it. |
| `memoryLevel` | `enum<SystemState.MemoryLevel>` | How short of memory the device runs, as `lowMemory` reports it. |
| `output` | `u32` | The output that the event is about or that the pointer is over, or 0 for the window of the app. |
| `display` | `string` | The display that a plugin provides and that took the input, or an empty text for the window of the app. |

### `haylen.platform.SystemVideoDecoders`

A singleton service. The decoders of video files of the platform, such as AVFoundation on Apple platforms, the media codecs of Android and Media Foundation on Windows, which open every video file that no decoder of `haylen.graphics.VideoDecoders` recognizes. The C++ layer calls it through `platform::SystemVideoDecodersClient` and implements it through `platform::SystemVideoDecodersProvider`.

Without a provider: This platform has no decoder of video files.

In Lua: the module `haylen.video` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `open(file: object<io.PackageReader>, path: string)` | `object<VideoReader>` | `any` | `failed`, `unsupported` | Opens a reader of the video file that a package reader reads, on a worker of the I/O pool, so several may open at once. The reader of the video takes the package reader and releases it with itself, and a call that fails releases the package reader at once. |

### `haylen.platform.AudioRoute`

A singleton service. The route of the system audio output: the speakers it plays, on a platform whose audio session opens fewer channels than the route has unless an app asks for them, such as iOS, iPadOS, tvOS and visionOS, and whether headphones play it, which binaural voices follow. The mixer asks for the channels of its layout, or for every channel of the route when its layout follows the output, before it opens the output, opens the output again when a change of the route leaves it with other speakers, and asks for the headphones when it starts, when the app becomes active and whenever the route changes. The C++ layer calls it through `platform::AudioRouteClient` and implements it through `platform::AudioRouteProvider`.

Without a provider: This platform tells nothing of the route of its output, so the output opens with every channel of its route and the mixer does not know whether headphones play it.

In Lua: the module `haylen.audio` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `getChannels()` | `u32` | `any` | None | Returns the most channels that the route of the output plays now, or 0 where the output opens with every channel of its route by itself, so the mixer asks for none. |
| `request(channels: u32)` | Nothing | `any` | `failed`, `unsupported` | Asks the system to open the output with the channels, at most those of the route, which the output takes the next time it opens. The mixer asks on the thread that opens the output, once the audio session of the app is active, and only where `getChannels` answers more than 0. |
| `getChanges()` | `u32` | `any` | None | Counts the changes of the route that the audio library of the engine does not hear itself, such as headphones that the person plugs into the jack of the same sound card, which the mixer reads once per frame and handles as a change of the route. A route whose changes the audio library hears answers 0. |
| `getHeadphones()` | `enum<Headphones>` | `frame` | None | Returns whether headphones play the route of the output now, as the system names the kind of the device that plays it, and `unknown` for a device whose kind the system does not name. |

#### The enum `AudioRoute.Headphones` of platform

Whether headphones play the output.

| Value | Description |
| --- | --- |
| `unknown` | The system does not tell, such as for a Bluetooth output that names no kind or an output through USB, either of which may be headphones or speakers. |
| `connected` | Headphones or a headset play the output, as the system names the kind of the device. |
| `disconnected` | Speakers play the output, such as those of the device, a television or a car. |

### `haylen.platform.AudioSession`

A singleton service. The audio session of the system, on a platform where the system decides how the sound of an app shares the speakers with the sound of other apps, such as the audio session of iOS, iPadOS, tvOS, visionOS and Mac Catalyst and the audio focus of Android. The audio plugin combines the requests of the owners of the app into one state, which it applies when it starts, whenever the state changes and once an interruption ends, so the system session follows the requests and the audio library of the engine never sets it. The C++ layer calls it through `platform::AudioSessionClient` and implements it through `platform::AudioSessionProvider`.

Without a provider: This platform plays the sound of every app along with the others, so the requests of the session change nothing of the system.

In Lua: The audio plugin applies the session that the requests of `haylen.audio` combine, so no script applies a session to the system itself.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `apply(state: struct<State>)` | Nothing | `frame` | `failed`, `unsupported` | Sets the session of the system to the state, such as the category, the mode and the options of the audio session and its activation on Apple platforms, and the audio focus, the usage and the mode of the audio manager on Android. An inactive state lets the sound of other apps play, while the output of the app keeps running. |

#### The enum `AudioSession.Category` of platform

How the sound of the app shares the speakers with the sound of other apps.

| Value | Description |
| --- | --- |
| `ambient` | Plays along with the sound of other apps and follows the silent switch of a phone. |
| `soloAmbient` | Silences the sound of other apps and follows the silent switch of a phone. |
| `playback` | Silences the sound of other apps unless it mixes with them, and plays with the silent switch on and in the background of an app that declares it. |

#### The struct `AudioSession.State` of platform

The session that the requests of the app combine into.

| Field | Type | Description |
| --- | --- | --- |
| `active` | `bool` | Whether a request holds the session now, such as while a voice of the app plays, and otherwise the app plays along with other apps and lets the system give the speakers to them. |
| `category` | `enum<Category>` | How the sound shares the speakers, the strongest category of the requests: playback before solo ambient before ambient. |
| `record` | `bool` | Whether a request records, such as a capture of the microphone, which wins over playing alone, so the session plays and records. |
| `voice` | `bool` | Whether a request asks for the voice mode of a call, which tunes the input and the output of the system for speech while any request asks for it. |
| `mixWithOthers` | `bool` | Whether the sound of other apps plays along, which holds only while every request accepts it. |

### `haylen.platform.NativeViewMakers`

A registry service. The makers of the native views of plugins that plugins add in any language that calls C, such as the engine part of a plugin on a desktop, which the platforms that show the views of engine parts ask for the view of a `nativeView` node. A view of a plugin holds one maker at a time. The C++ layer calls it through `platform::NativeViewMakersClient` and implements it through `platform::NativeViewMakersProvider`.

Without a provider: This platform makes no native views of engine parts, so a maker that a plugin adds never makes a view.

In Lua: the module `haylen.ui` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `add(plugin: string, view: string, maker: object<NativeViewMaker>, owner: owner)` | `handle<NativeViewMaker>` | `frame` | `invalid`, `stale`, `unsupported` | Makes the view of the plugin with the maker until it is removed or its owner ends. Fails with `invalid` for an empty plugin or view, or a view that another maker makes. |
| `remove(maker: handle<NativeViewMaker>)` | Nothing | `frame` | `stale`, `unsupported` | Removes a maker, while the views that it made stay until their nodes let them go. |

### `haylen.platform.NativeCalls`

A singleton service. The native parts of plugins in the language of the platform, such as Swift, Kotlin or JavaScript, which answer the calls of apps through `haylen.platform.NativeReplies` from any thread. A runtime provides it where its platform runs such parts, and the engine answers every call of a platform without it with the code `noHandler`, after the handlers of `haylen.platform.BridgeHandlers` had their turn. The C++ layer calls it through `platform::NativeCallsClient` and implements it through `platform::NativeCallsProvider`.

Without a provider: This platform runs no native parts of plugins in its own language.

In Lua: the module `haylen.bridge` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `getPlugins()` | `struct<Plugins>` | `frame` | `failed`, `unsupported` | Returns the plugins whose native part the platform loaded, which stay valid until the next call. |
| `dispatch(call: struct<Call>)` | Nothing | `frame` | `failed`, `unsupported` | Hands a call to the handlers of the platform, which answer it exactly once through `haylen.platform.NativeReplies`. A method without a handler answers with the code `noHandler`. |
| `cancel(id: u64)` | Nothing | `frame` | `failed`, `unsupported` | Tells the handler of a call that the app gave it up. |
| `reportError(report: string)` | Nothing | `frame` | `failed`, `unsupported` | Hands the platform the record of a failure that stopped the app, for an embedder that follows the errors of the app, such as the page of a browser or a player without a screen that exits with a failure. The native parts of plugins hear the failure as the event `appErrorRaised` through `deliver`. |
| `deliver(event: string, payload: string)` | Nothing | `frame` | `failed`, `unsupported` | Hands an event of the engine to the native listeners of its name, which `addListener` of `haylen.platform.NativeReplies` added. |

#### The struct `NativeCalls.Plugins` of platform

The plugins whose native part the platform loaded.

| Field | Type | Description |
| --- | --- | --- |
| `ids` | `list<string>` | The ids of the plugins. |

#### The struct `NativeCalls.Call` of platform

A call of an app to the native part of a plugin.

| Field | Type | Description |
| --- | --- | --- |
| `id` | `u64` | The id of the call, which its answer names. |
| `method` | `string` | The method, such as `device-camera.scan`. |
| `params` | `string` | The parameters as JSON text. |
| `buffers` | `list<bytes>` | The byte buffers that the parameters refer to, which stay valid until the call returns. |
| `views` | `list<view>` | The data views that the parameters refer to, which stay valid until the call returns, so a part that keeps one takes its own reference. |

### `haylen.platform.Screens`

A singleton service. The screens of plugins in the language of the platform, such as a paywall, a sign-in flow or a payment page, which show over the app until they end with one result through `haylen.platform.NativeReplies`. A runtime provides it where its platform shows such screens, and the engine ends every screen of a platform without it with the code `noHandler`. The C++ layer calls it through `platform::ScreensClient` and implements it through `platform::ScreensProvider`.

Without a provider: This platform shows no screens of plugins.

In Lua: the module `haylen.bridge` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `open(request: struct<Request>)` | Nothing | `frame` | `failed`, `unsupported` | Opens the screen over the app, which the engine covered already, and ends it exactly once with the same id, with its result or a failure, such as `cancelled` when the person closed it, `notActive` when the platform cannot present it now or `unsupported`. |
| `cancel(id: u64)` | Nothing | `frame` | `failed`, `unsupported` | Dismisses a screen that the app gave up, where the platform can, which still ends it once it is gone. |

#### The struct `Screens.Request` of platform

The screen of a plugin that the app asks the platform to open. The platform keeps the id, the plugin, the screen and the state where they survive the end of the process, so a result that arrives after the app started again still reaches it with the state.

| Field | Type | Description |
| --- | --- | --- |
| `id` | `u64` | The id of the screen, which its end names. |
| `plugin` | `string` | The id of the plugin. |
| `screen` | `string` | The name of the screen in the plugin. |
| `params` | `string` | The parameters as JSON text. |
| `buffers` | `list<bytes>` | The byte buffers that the parameters refer to, which stay valid until the call returns. |
| `views` | `list<view>` | The data views that the parameters refer to, which stay valid until the call returns. |
| `state` | `string` | The state that the app keeps with the screen as JSON text. |
| `opaque` | `bool` | Whether the screen hides the app completely. |

### `haylen.platform.NativeReplies`

A singleton service. What the native parts of plugins answer the engine, which the runtime of every platform hands over from any thread: the results of calls, their events and the ends of screens. Results and events that arrive while no app runs are dropped, besides the events that engine parts keep for the next app, and the end of a screen waits for the next app. The plugin of the runtime provides it. The C++ layer calls it through `platform::NativeRepliesClient` and implements it through `platform::NativeRepliesProvider`.

In Lua: the module `haylen.bridge` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `resolve(reply: struct<Reply>)` | Nothing | `any` | `unsupported` | Answers a call of `haylen.platform.NativeCalls`. |
| `emit(event: struct<Event>)` | Nothing | `any` | `invalid`, `unsupported` | Sends an event of a plugin to the app. Fails with `invalid` for an event without a name. |
| `finishScreen(reply: struct<Reply>)` | Nothing | `any` | `unsupported` | Ends a screen of `haylen.platform.Screens`. |
| `restoreScreen(restored: struct<Restored>)` | Nothing | `any` | `unsupported` | Ends a screen that the platform kept across the end of the process, which the next app hears with the state it kept. |
| `addListener(event: string)` | `u64` | `any` | `invalid`, `unsupported` | Adds a native listener of an event of the engine, so every engine from then on hands the event to the platform through `deliver` of `haylen.platform.NativeCalls`, until `removeListener` removes the listener. An event reaches the platform while any listener of its name remains. Fails with `invalid` for an empty name. |
| `removeListener(listener: u64)` | Nothing | `any` | `invalid`, `unsupported` | Removes a native listener that `addListener` added. Fails with `invalid` for a listener that is not there. |

#### The struct `NativeReplies.Reply` of platform

The answer to a call or the end of a screen.

| Field | Type | Description |
| --- | --- | --- |
| `id` | `u64` | The id of the call or the screen. |
| `ok` | `bool` | Whether the call or the screen succeeded. |
| `value` | `string` | The result, or the failure with its message, its code and its data, as JSON text. |
| `buffers` | `list<bytes>` | The byte buffers that the JSON refers to. |

#### The struct `NativeReplies.Event` of platform

An event of a plugin for the app.

| Field | Type | Description |
| --- | --- | --- |
| `name` | `string` | The name of the event, such as `device-camera.frame`. |
| `payload` | `string` | The payload as JSON text. |
| `buffers` | `list<bytes>` | The byte buffers that the JSON refers to. |
| `retain` | `bool` | Whether the event waits for the first listener of its name. |
| `batched` | `bool` | Whether the event reaches the listeners in the list of its frame. |
| `keep` | `bool` | Whether the event waits for the next app while no app runs, as the events of engine parts of the process while the app launches or restarts do. |

#### The struct `NativeReplies.Restored` of platform

The end of a screen that the platform kept across the end of the process.

| Field | Type | Description |
| --- | --- | --- |
| `plugin` | `string` | The id of the plugin. |
| `screen` | `string` | The name of the screen. |
| `state` | `string` | The state that the app kept with the screen as JSON text. |
| `ok` | `bool` | Whether the screen succeeded. |
| `value` | `string` | The result or the failure as JSON text. |
| `buffers` | `list<bytes>` | The byte buffers that the JSON refers to. |

### `haylen.platform.BridgeHandlers`

A registry service. The handlers of the calls of apps that plugins add in any language that calls C, such as the engine part of a plugin on a desktop, which answer before the native parts of the platform on every platform. A method holds one handler at a time. The C++ layer calls it through `platform::BridgeHandlersClient` and implements it through `platform::BridgeHandlersProvider`.

In Lua: the module `haylen.bridge` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `add(method: string, handler: object<BridgeHandler>, owner: owner)` | `handle<BridgeHandler>` | `frame` | `invalid`, `stale` | Answers the calls of the method with the handler until it is removed or its owner ends. Fails with `invalid` for an empty method or a method that another handler answers. |
| `remove(handler: handle<BridgeHandler>)` | Nothing | `frame` | `stale` | Removes a handler. |
| `find(method: string)` | `object<BridgeHandler>` | `frame` | None | Returns the handler that answers the calls of a method, which the engine hands every call of the app to before the native parts of the platform, or a null object for a method that no handler answers. |

### `haylen.platform.ReloadHandlers`

A registry service. The handlers that decide how the changed files of a folder or an extension reload in development, before the rules of hot reload and the handlers added before them. Hot reload watches the files of their folders and extensions, and the development server pushes them by the same rules. The C++ layer calls it through `platform::ReloadHandlersClient` and implements it through `platform::ReloadHandlersProvider`.

In Lua: Scripts add their handlers with `hotReload.addHandler`, which reaches hot reload through its C++ API.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `add(folder: string, extension: string, handler: object<ReloadHandler>, owner: owner)` | `handle<ReloadHandler>` | `frame` | `invalid`, `stale` | Hands the changed files of the folder, of the extension or of both to the handler until it is removed or its owner ends. Fails with `invalid` for neither a folder nor an extension, a folder outside the source and the content of the app and its plugins and an extension without its dot. |
| `remove(handler: handle<ReloadHandler>)` | Nothing | `frame` | `stale` | Removes a handler. |

### `haylen.platform.DebugChannel`

A singleton service. The way of the debugger of a language runtime to its client in development, the editor that `haylen app run --debugger-port` serves through the development server, whose messages reach the runtime through `haylen.core.Application`. Outside development nothing listens, and the frames never halt. The C++ layer calls it through `platform::DebugChannelClient` and implements it through `platform::DebugChannelProvider`.

In Lua: The debugger of Lua belongs to the Lua layer, which reaches the development session through its C++ API.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `send(message: string)` | Nothing | `frame` | `invalid` | Hands a message to the debugger client, the JSON text of a response or an event of the Debug Adapter Protocol, such as the event `stopped` of a breakpoint, while a client is connected. |
| `canHalt()` | `bool` | `frame` | None | Answers whether the frames of the app may halt, such as at a breakpoint, which a page, whose one thread delivers every message, and an app outside development never do. |
| `pumpHalted()` | `bool` | `frame` | `failed` | Keeps the platform responsive while the runtime holds the code of the app halted and hands the runtime the messages of the client that arrived, and answers whether the halt must end, such as when the window closes. Each call waits a few milliseconds before it answers, so the runtime calls it in a loop until the client lets the app go on or the call answers true. A failure, such as one of the messages it hands over, ends the halt too. |

### `haylen.platform.ScreenOpeners`

A registry service. The openers of the screens of plugins that plugins add in any language that calls C, which open their screens before the screens of the platform on every platform. A screen of a plugin holds one opener at a time. The C++ layer calls it through `platform::ScreenOpenersClient` and implements it through `platform::ScreenOpenersProvider`.

In Lua: the module `haylen.bridge` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `add(plugin: string, screen: string, opener: object<ScreenOpener>, owner: owner)` | `handle<ScreenOpener>` | `frame` | `invalid`, `stale` | Opens the screen of the plugin with the opener until it is removed or its owner ends. Fails with `invalid` for an empty plugin or screen, or a screen that another opener opens. |
| `remove(opener: handle<ScreenOpener>)` | Nothing | `frame` | `stale` | Removes an opener. |
| `find(plugin: string, screen: string)` | `object<ScreenOpener>` | `frame` | None | Returns the opener of a screen of a plugin, which the engine hands every screen that the app opens to before the screens of the platform, or a null object for a screen that no opener opens. |

### `haylen.platform.Streams`

A singleton service. The video and audio streams of plugins, such as the frames of a camera or the samples of a microphone, which the app draws and plays by the id of the plugin and the name of the stream. A stream lives as long as the process, so it outlives the apps that restart under it. The plugin of the runtime provides it. The C++ layer calls it through `platform::StreamsClient` and implements it through `platform::StreamsProvider`.

In Lua: the module `haylen.bridge` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `openVideo(options: struct<VideoOptions>)` | `object<VideoStream>` | `any` | `invalid`, `unsupported` | Returns the video stream of the plugin with the name, which it opens the first time. Fails with `invalid` for an empty plugin or name, or a stream that is open with another format. |
| `openAudio(options: struct<AudioOptions>)` | `object<AudioStream>` | `any` | `invalid`, `unsupported` | Returns the audio stream of the plugin with the name, which it opens the first time. Fails with `invalid` for an empty plugin or name, a rate, channel count or capacity of 0 or more than the mixer takes, or a stream that is open with another format. |

#### The enum `Streams.PixelFormat` of platform

The pixel formats of video streams, four bytes per pixel.

| Value | Description |
| --- | --- |
| `rgba8` | Red, green, blue and alpha, one byte each. |
| `bgra8` | Blue, green, red and alpha, one byte each. |

#### The enum `Streams.SampleFormat` of platform

The sample formats of audio streams.

| Value | Description |
| --- | --- |
| `float32` | Floats of 32 bits from -1 to 1. |
| `int16` | Signed integers of 16 bits. |

#### The struct `Streams.VideoOptions` of platform

The video stream to open.

| Field | Type | Description |
| --- | --- | --- |
| `plugin` | `string` | The id of the plugin. |
| `name` | `string` | The name of the stream in the plugin. |
| `format` | `enum<PixelFormat>` | The pixel format of the frames. |
| `width` | `u32` | The width until the first frame, or 0. |
| `height` | `u32` | The height until the first frame, or 0. |

#### The struct `Streams.AudioOptions` of platform

The audio stream to open.

| Field | Type | Description |
| --- | --- | --- |
| `plugin` | `string` | The id of the plugin. |
| `name` | `string` | The name of the stream in the plugin. |
| `sampleRate` | `u32` | The frames in each second. |
| `channels` | `u32` | The channels of each frame. |
| `format` | `enum<SampleFormat>` | The sample format. |
| `capacity` | `u32` | The frames that the ring of samples holds. |

### `haylen.platform.Covers`

A singleton service. The covers of the app by native UI of plugins, such as a share sheet or a dialog of the system. While any cover lasts, the app is inactive, halted and muted. Covers belong to the process, so they outlive the apps that restart under them. The plugin of the runtime provides it. The C++ layer calls it through `platform::CoversClient` and implements it through `platform::CoversProvider`.

In Lua: Native UI of plugins covers the app, and scripts hear the cover as the app turns inactive through `haylen.events`.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `cover()` | `object<Cover>` | `any` | None | Covers the app until the cover is released. |

### `haylen.platform.DataViews`

A singleton service. The data views that plugins in any language that calls C share with the app without a copy, which the calls of `haylen.platform.NativeCalls` carry and the JSON of answers and events names by their tokens. A view lives while a reference to it lasts. The plugin of the runtime provides it. The C++ layer calls it through `platform::DataViewsClient` and implements it through `platform::DataViewsProvider`.

In Lua: Scripts share the same views through the module `dataview`.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `allocate(size: u64)` | `view` | `any` | `outOfMemory` | Allocates a view of zeroed bytes with one reference, which the caller releases. |
| `retain(view: view)` | Nothing | `any` | `invalid` | Takes another reference to a view, which the caller releases. |
| `release(view: view)` | Nothing | `any` | `invalid` | Lets go of a reference to a view, which frees the view with its last reference. |
| `read(view: view)` | `bytes` | `any` | `invalid` | Returns the bytes of a view, which stay valid while the caller holds a reference to it. |
| `write(view: view, offset: u64, bytes: bytes)` | Nothing | `any` | `invalid` | Copies bytes into a view at an offset. Fails with `invalid` for bytes that end past the end of the view. |
| `getToken(view: view)` | `string` | `frame` | `invalid` | Returns the token that names a view in the JSON of an answer or an event. The token owns nothing, so the caller keeps the view alive until the call that carries the token returns. |

### `haylen.platform.SystemDisplays`

A singleton service. The displays of the device and where the window of the app shows among them, which the runtime of every platform provides, since every platform has at least the display that shows the app. The engine lists them with the displays that plugins add through `haylen.platform.Displays`. The C++ layer calls it through `platform::SystemDisplaysClient` and implements it through `platform::SystemDisplaysProvider`.

In Lua: the module `haylen.display` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `getDisplays()` | `struct<List>` | `frame` | `failed` | Returns every display of the device, at least one, which stay valid until the next call. A device whose system hides some displays until the person lets the app see every screen, as a browser does, lists only the ones it shows. |
| `getWindowDisplayId()` | `string` | `frame` | `failed` | Returns the id of the display that shows the window of the app. |
| `hasUnlistedDisplays()` | `bool` | `frame` | None | Returns whether the device has displays that `getDisplays` leaves out until the person lets the app see every screen. |
| `requestEveryScreen(answer: callback<Answer>)` | Nothing | `frame` | `failed` | Asks the system to list every display of the device, and answers once on the frame thread with `granted` once `getDisplays` holds them, or with `denied` or `unsupported` and the sentence that says why. A platform that lists every display already answers `granted` at once. |
| `getWindowFrame()` | `rect` | `frame` | `failed` | Returns the content area of the window in points, with y down from the top left corner of the primary display, which is the whole display where the window fills it. |

#### The struct `SystemDisplays.Mode` of platform

A mode that a display can run in for exclusive fullscreen, in pixels.

| Field | Type | Description |
| --- | --- | --- |
| `width` | `u32` | The width in pixels. |
| `height` | `u32` | The height in pixels. |
| `refreshRate` | `f32` | The refreshes per second, or 0 where the system does not tell. |
| `scale` | `f32` | The pixels in each point. |

#### The struct `SystemDisplays.Display` of platform

A display of the device.

| Field | Type | Description |
| --- | --- | --- |
| `id` | `string` | The id of the display, which stays the same while the display stays connected. |
| `name` | `string` | The name that the system gives the display. |
| `bounds` | `rect` | The area of the display in points, with y down from the top left corner of the primary display. |
| `workArea` | `rect` | The part of the bounds that the bars and docks of the system leave free. |
| `scale` | `f32` | The pixels in each point. |
| `refreshRate` | `f32` | The refreshes per second, or 0 where the system does not tell. |
| `headroom` | `f32` | The brightest light that the display shows now as a multiple of the white of standard content, which is 1 for a display of standard range and where the system does not tell. |
| `primary` | `bool` | Whether the system calls it the primary display. |
| `modes` | `list<struct<Mode>>` | The modes for exclusive fullscreen, or none where the platform has no such fullscreen. |

#### The struct `SystemDisplays.List` of platform

The displays of the device.

| Field | Type | Description |
| --- | --- | --- |
| `displays` | `list<struct<Display>>` | Every display, at least one. |

### `haylen.platform.DeviceScreen`

A singleton service. What the screen of a phone, a tablet, a watch or a TV holds around the app: the safe area, the orientation and its lock, the status bar, the gestures of the system at its edges, a fold, cutouts, a round shape and the ambient mode. The runtime of a platform provides it where its screen has any of them. The C++ layer calls it through `platform::DeviceScreenClient` and implements it through `platform::DeviceScreenProvider`.

Without a provider: The screen of this platform is a rectangular landscape screen whose whole area is safe, without a status bar, gestures of the system, a fold, cutouts or an ambient mode, and its window does not turn, so it takes no lock of its orientation.

In Lua: the module `haylen.window` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `getSafeAreaInsets()` | `struct<EdgeInsets>` | `frame` | None | Returns the insets of the screen area that the interface of the app must avoid. |
| `getOrientation()` | `enum<Orientation>` | `frame` | None | Returns the shape of the screen now, `landscape` or `portrait`. |
| `lockOrientation(orientation: enum<Orientation>, answer: callback<Answer>)` | Nothing | `frame` | `unsupported` | Keeps the screen in the orientations of the lock, or frees it for `any`, and answers once on the frame thread with `granted` once the screen keeps them, or with `unsupported` and the sentence that says why where the system keeps the orientation of the window itself. |
| `setStatusBar(value: enum<StatusBar>)` | Nothing | `frame` | None | Shows or hides the status bar with its content color. |
| `getStatusBarHeight()` | `f32` | `frame` | None | Returns the height of the status bar, or 0 while none shows. |
| `setSystemGestures(value: enum<SystemGestures>)` | Nothing | `frame` | None | Applies how the gestures of the system at the edges of the screen answer a swipe. |
| `getFold()` | `struct<Fold>` | `frame` | None | Returns the fold across the window, or a fold that is not present. |
| `getCutouts()` | `struct<Cutouts>` | `frame` | None | Returns the cutouts of the screen over the window, which stay valid until the next call. |
| `isRound()` | `bool` | `frame` | None | Returns whether the screen is round, such as the screen of a watch, whose corners show nothing. |
| `getAmbient()` | `struct<Ambient>` | `frame` | None | Returns the ambient mode of the screen, in which the platform plays a frame of the app only when the mode changes and when the system asks for an update, about once a minute. |

#### The enum `DeviceScreen.Orientation` of platform

The shape of the screen as the person holds the device.

| Value | Description |
| --- | --- |
| `landscape` | The screen is wider than it is tall. |
| `portrait` | The screen is taller than it is wide. |
| `any` | Either shape, which only a lock asks for. |

#### The enum `DeviceScreen.StatusBar` of platform

How the status bar shows over the app.

| Value | Description |
| --- | --- |
| `hidden` | No status bar shows. |
| `auto` | The status bar shows with the content color of the theme of the system. |
| `light` | The status bar shows light content for a dark app. |
| `dark` | The status bar shows dark content for a light app. |

#### The enum `DeviceScreen.SystemGestures` of platform

How the gestures of the system at the edges of the screen answer a swipe.

| Value | Description |
| --- | --- |
| `system` | At once, with the home indicator showing. |
| `deferred` | Only on a second swipe, so the app keeps the first one. |
| `autoHideIndicator` | At once, with a home indicator that hides until the person touches the screen. |

#### The enum `DeviceScreen.FoldAxis` of platform

The direction that a fold runs across the window.

| Value | Description |
| --- | --- |
| `vertical` | From the top to the bottom of the window. |
| `horizontal` | From one side of the window to the other. |

#### The enum `DeviceScreen.FoldState` of platform

How far a fold is opened.

| Value | Description |
| --- | --- |
| `flat` | The fold is opened flat. |
| `halfOpened` | The fold is half opened, as a book or a laptop. |

#### The struct `DeviceScreen.Fold` of platform

The fold of a foldable device, or the hinge between the two screens of a dual-screen device, across the window.

| Field | Type | Description |
| --- | --- | --- |
| `present` | `bool` | Whether the window has a fold, which none of the other fields describe without one. |
| `bounds` | `rect` | The area of the fold in framebuffer pixels, empty in width or height for a seamless fold. |
| `axis` | `enum<FoldAxis>` | The direction that the fold runs. |
| `state` | `enum<FoldState>` | How far the fold is opened. |
| `separating` | `bool` | Whether the fold separates the window into two segments that content should not cross. |
| `occluding` | `bool` | Whether a hinge hides the content under its bounds. |

#### The struct `DeviceScreen.Cutouts` of platform

The parts of the screen over the window that show no content, such as a notch or the hole of a camera.

| Field | Type | Description |
| --- | --- | --- |
| `areas` | `list<rect>` | Each cutout in framebuffer pixels. |

#### The struct `DeviceScreen.Ambient` of platform

The ambient mode of the screen of a watch, which keeps the app on the screen dimmed and still while the person does not look at it.

| Field | Type | Description |
| --- | --- | --- |
| `active` | `bool` | Whether the screen is in the ambient mode. |
| `lowBit` | `bool` | Whether the screen shows only a few colors in the ambient mode, so the app draws without gradients and antialiasing. |
| `burnInProtection` | `bool` | Whether the screen can burn in, so the app keeps large bright areas off the screen and moves what it shows a little now and then. |

### `haylen.platform.Desktop`

A singleton service. The desktop of a platform where the app runs in a window that moves among other windows, as on Windows, macOS and Linux. The runtime of a platform provides it only where the platform has such a desktop. The C++ layer calls it through `platform::DesktopClient` and implements it through `platform::DesktopProvider`.

Without a provider: This platform has no desktop, so the window of the app fills its screen or the place that the system gives it, takes no style, background, place, passthrough or drag of its own, and gives native libraries no window.

In Lua: the module `haylen.window` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `setWindowStyle(style: struct<Style>)` | Nothing | `frame` | `unsupported` | Gives the window the decorations, the level and the taskbar presence of the style, which also decides whether the person can resize it. The platform keeps the style while the window fills its screen, and gives it back once the window leaves fullscreen. A platform whose window system keeps the level of every window and the list of its taskbar to itself, such as a Wayland compositor, answers `unsupported` with the reason for a style that asks to stay above the other windows or to leave the taskbar. |
| `setWindowBackground(color: color)` | Nothing | `frame` | None | Gives the window the color it shows where the app has not drawn yet, on a system that paints a window itself as it shows it. |
| `setWindowFrame(frame: rect)` | Nothing | `frame` | `unsupported` | Moves and sizes the content area of the window in the points of the desktop. A platform whose window system places every window itself, such as a Wayland compositor, sizes the window and answers `unsupported` with the reason for a place other than the one the window has. |
| `setMousePassthrough(mode: enum<Passthrough>, regions: list<struct<Region>>)` | Nothing | `frame` | `unsupported` | Lets clicks through the window as the mode says. A platform whose window system lacks what lets clicks through a window answers `unsupported` with the reason. |
| `startWindowDrag()` | Nothing | `frame` | `unsupported` | Moves the window with the mouse while the left button that went down last stays down, and does nothing once it is up. A platform whose window system lacks what moves a window answers `unsupported` with the reason. |
| `getWindowLimits()` | `struct<Limits>` | `frame` | None | Returns what the window system of the session keeps to itself, which the engine leaves out of the options of `haylen.json` that the window opens and starts with. |
| `watchWindow()` | Nothing | `frame` | None | Starts following the window once it opened, so its moves and the changes of the displays reach the app. |
| `updateWindow()` | Nothing | `frame` | None | Reads what happened to the window since the last frame, before every frame of the app. |

#### The enum `Desktop.Passthrough` of platform

Where clicks pass through the window to what lies under it.

| Value | Description |
| --- | --- |
| `off` | Nowhere, so the window takes every click. |
| `whole` | Everywhere in the window. |
| `regions` | Everywhere outside the regions where the app keeps the mouse. |

#### The struct `Desktop.Style` of platform

The options of the window that the platform turns into its decorations, window levels and hints at once, because they depend on each other there.

| Field | Type | Description |
| --- | --- | --- |
| `transparent` | `bool` | Whether the desktop shows through where the app draws nothing. |
| `resizable` | `bool` | Whether the person can resize the window. |
| `decorated` | `bool` | Whether the window has the title bar and borders of the system. |
| `alwaysOnTop` | `bool` | Whether the window stays above the other windows. |
| `shownInTaskbar` | `bool` | Whether the taskbar or the Dock lists the window. |

#### The struct `Desktop.Region` of platform

A polygon of the window where the app keeps the mouse.

| Field | Type | Description |
| --- | --- | --- |
| `points` | `list<vec2>` | The outline of the polygon in framebuffer pixels. |

#### The struct `Desktop.Limits` of platform

What the window system of the session keeps to itself, so the window of the app takes only the rest of its options.

| Field | Type | Description |
| --- | --- | --- |
| `placesWindows` | `bool` | Whether the window system places every window itself, so the window keeps the place it gets. |
| `choosesLevels` | `bool` | Whether the window system keeps every window at the level it chooses, so no window stays above the others. |
| `listsEveryWindow` | `bool` | Whether the taskbar of the window system lists every window. |

### `haylen.platform.NativeHandles`

A singleton service. The window and the views of the app as the system of each platform knows them, with the thread that each one belongs to, so the engine part of a plugin reaches the native window, such as to open a child dialog, a tray icon or a menu of the Dock. A handle belongs to the main thread of the system unless its field says otherwise, and a part that runs on another thread reaches it through `haylen.platform.MainThread`. The C++ layer calls it through `platform::NativeHandlesClient` and implements it through `platform::NativeHandlesProvider`.

Without a provider: This platform shows no window of the system.

In Lua: The handles are addresses of objects of the system, which only native code reads, and scripts reach the window through `haylen.window`.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `get()` | `struct<Handles>` | `frame` | None | Returns the handles of the window that the app shows now, which change when the platform opens the window again, such as when Android gives the activity a new surface. |

#### The enum `NativeHandles.System` of platform

The window system that the handles belong to.

| Value | Description |
| --- | --- |
| `none` | No window is open, such as while an engine without a window runs a background task. |
| `appKit` | AppKit of macOS. |
| `uiKit` | UIKit of iOS, iPadOS, Mac Catalyst, tvOS and visionOS. |
| `android` | The activity and the native window of Android. |
| `win32` | The windows of Win32 on Windows. |
| `x11` | X11 on Linux. |
| `wayland` | Wayland on Linux. |
| `web` | The canvas of a web page. |

#### The struct `NativeHandles.Handles` of platform

The handles of the window of the app. A field that the window system does not have is 0 or empty.

| Field | Type | Description |
| --- | --- | --- |
| `system` | `enum<System>` | The window system of the handles. |
| `window` | `u64` | The window: the address of the `NSWindow` of AppKit or the `UIWindow` of UIKit, which Objective-C reads back with a `__bridge` cast, the `ANativeWindow` of Android, which any thread may use while the window lasts, the `HWND` of Windows, the id of the X11 `Window` or the address of the `wl_surface` of Wayland. |
| `view` | `u64` | The address of the view that the app draws into, the content view of the `NSWindow` or the view of the root view controller of UIKit. |
| `viewController` | `u64` | The address of the root view controller of the window of UIKit, which presents the screens of plugins. |
| `scene` | `u64` | The address of the `UIWindowScene` of the window of UIKit. |
| `activity` | `u64` | The global reference of JNI to the activity of Android, `dev.haylen.HaylenActivity`, which every thread that JNI attached reaches and whose views belong to the main thread. |
| `javaVm` | `u64` | The address of the `JavaVM` of Android, which attaches the threads of a part to JNI. |
| `display` | `u64` | The connection to the window system that the window belongs to, the address of the X11 `Display` or of the `wl_display` of Wayland, which belongs to the frame thread, so a part that runs a window of its own opens its own connection. |
| `canvas` | `string` | The selector of CSS of the canvas of a web page, which the scripts of the page find it by. |
| `frameOnMain` | `bool` | Whether the frames of the engine run on the main thread of the system, as on Apple platforms, Windows, Linux and a web page, so the frame thread reaches every handle directly, while on Android and in the worker of a web page the main thread is another thread. |

### `haylen.platform.MainThread`

A singleton service. Runs work on the main thread of the system, the thread of the windows and views of the platform, where the system wants the calls to its user interface, such as to open a child dialog, a tray icon or a menu of the Dock. The works run after the call that asked for them returns, in the order that they were asked for. The C++ layer calls it through `platform::MainThreadClient` and implements it through `platform::MainThreadProvider`.

Without a provider: This platform has no main thread that native code reaches, as in the worker of a web page, whose page runs the web modules of the plugins instead.

In Lua: Lua runs only on the frame thread, and scripts reach the user interface of the system through the engine and the plugins.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `run(work: callback<Run>, options: struct<Options>)` | Nothing | `frame` | `invalid`, `stale`, `failed`, `unsupported` | Runs the work once on the main thread, later than the call and never inside it. The work is released on the frame thread once it ran or was dropped, and a failure of the work reaches the frame thread as an error of the engine. |

#### The struct `MainThread.Run` of platform

What the work receives on the main thread.

| Field | Type | Description |
| --- | --- | --- |
| `frameThread` | `bool` | Whether the main thread is the frame thread, so the work may also call the engine. |

#### The struct `MainThread.Options` of platform

How the work runs.

| Field | Type | Description |
| --- | --- | --- |
| `owner` | `owner` | The owner whose end drops the work before it starts, or 0. A work that started runs to its end. |

### `haylen.platform.WindowsMessages`

A registry service. The hooks that see the messages that the message queue of the window of the app receives on Windows before the window procedure does, such as the messages of a tray icon, of a hot key or of a device that a plugin registers, and that may keep a message from the window. The hooks see each message in the order that they were added, and the messages that Windows sends to the window procedure directly never reach them. The C++ layer calls it through `platform::WindowsMessagesClient` and implements it through `platform::WindowsMessagesProvider`.

Without a provider: This platform is not Windows, so it has no messages of Windows.

In Lua: A hook answers each message as it arrives on the frame thread, and scripts hear the window through `haylen.window` and the events of the engine.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `add(hook: object<WindowsMessageHook>, owner: owner)` | `handle<WindowsMessageHook>` | `frame` | `invalid`, `stale`, `unsupported` | Shows the hook every message of the queue of the window until it is removed or its owner ends. |
| `remove(hook: handle<WindowsMessageHook>)` | Nothing | `frame` | `stale`, `unsupported` | Removes a hook. |

### `haylen.platform.Clipboard`

A singleton service. The clipboard of the system, which the app writes text to and reads text from. The runtime of a platform provides it where the platform has a clipboard that apps reach. The C++ layer calls it through `platform::ClipboardClient` and implements it through `platform::ClipboardProvider`.

Without a provider: This platform has no clipboard that apps reach, so the app can neither copy nor paste, and its clipboard reads as empty.

In Lua: the module `haylen.system` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `setText(text: string, answer: callback<Answer>)` | Nothing | `frame` | `unsupported` | Puts the text on the clipboard, and answers once with `granted` once the system took it, or with the state and the sentence of its refusal. The platform may answer during the call or later, from any thread. |
| `getText()` | `string` | `frame` | None | Returns the text of the clipboard that the app may read at once without asking the person, or an empty text, which stays valid until the next call. |
| `readText(contents: callback<Contents>)` | Nothing | `frame` | `unsupported` | Reads the text of the clipboard, asking the person first where the system does, and answers once with what it found. The platform may answer during the call or later, from any thread. |

#### The struct `Clipboard.Contents` of platform

What a read of the clipboard found.

| Field | Type | Description |
| --- | --- | --- |
| `answer` | `struct<Answer>` | Whether the system let the app read the clipboard. |
| `text` | `string` | The text of the clipboard, empty unless the answer is `granted`. |

### `haylen.platform.SafeArea`

A singleton service. The safe area of the window, which the interface of the app keeps inside: the safe area of the screen around the app, or of its simulation, widened on each edge by what the native views of plugins reserve there, and the whole window while the app has no window to show. The engine provides it for every platform. The C++ layer calls it through `platform::SafeAreaClient` and implements it through `platform::SafeAreaProvider`.

In Lua: the module `haylen.viewport` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `getInsets()` | `struct<EdgeInsets>` | `frame` | None | Returns the insets of the safe area from the edges of the window. |

#### The event `SafeArea.SafeAreaChanged` of platform

The insets of the safe area changed, such as when the device turned, the simulation of the safe area changed, the window attached or a native view reserved an edge.

| Field | Type | Description |
| --- | --- | --- |
| `left` | `f32` | The inset from the left edge in framebuffer pixels. |
| `top` | `f32` | The inset from the top edge in framebuffer pixels. |
| `right` | `f32` | The inset from the right edge in framebuffer pixels. |
| `bottom` | `f32` | The inset from the bottom edge in framebuffer pixels. |

### `haylen.platform.Gamepads`

A singleton service. The gamepads of the platform in their slots, with their buttons, sticks, triggers, motion sensors and touchpads, and their rumble. The runtime of a platform provides it where the platform reads gamepads. The C++ layer calls it through `platform::GamepadsClient` and implements it through `platform::GamepadsProvider`.

Without a provider: This platform reads no gamepads, so none connects, none rumbles and none runs its motion sensors.

In Lua: the module `haylen.input` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `poll()` | `struct<Pads>` | `frame` | None | Reads the gamepads once for the frame. |
| `setMotion(sensors: list<bool>)` | Nothing | `frame` | None | Runs the motion sensors whose places are set on every gamepad that has them, also on those that connect later, or stops them all with none set. |
| `rumble(slot: u32, low: f32, high: f32, seconds: f32)` | Nothing | `frame` | None | Runs the low and the high frequency motors of the gamepad in a slot, each from 0 to 1, for the seconds, where the gamepad rumbles, and stops them with 0. |

#### The enum `Gamepads.Labels` of platform

How a gamepad labels its face buttons, by their layout.

| Value | Description |
| --- | --- |
| `unknown` | The layout is unknown. |
| `letters` | Letters with A at the bottom and B on the right. |
| `swappedLetters` | Letters with B at the bottom and A on the right. |
| `shapes` | Shapes. |

#### The struct `Gamepads.Finger` of platform

A finger on a touchpad of a gamepad.

| Field | Type | Description |
| --- | --- | --- |
| `down` | `bool` | Whether the finger touches the touchpad. |
| `touchpad` | `u32` | The touchpad that the finger touches, from 0. |
| `position` | `vec2` | The position of the finger from 0 to 1 across the touchpad from its top left corner. |
| `pressure` | `f32` | The pressure of the finger from 0 to 1. |

#### The struct `Gamepads.Pad` of platform

What a slot of gamepads holds in a frame. The axes of the motion sensors follow the face of a gamepad that lies flat in the hands, with x to the right, y away from the person and z out of the face.

| Field | Type | Description |
| --- | --- | --- |
| `connected` | `bool` | Whether a gamepad is in the slot, which none of the other fields describe without one. |
| `name` | `string` | The name of the gamepad that its system reports. |
| `labels` | `enum<Labels>` | How the gamepad labels its face buttons. |
| `vendor` | `u32` | The USB vendor id of the maker of the gamepad, or 0 where its system reports none, such as the GameController framework of Apple platforms. |
| `product` | `u32` | The USB product id of the gamepad, or 0 where its system reports none. |
| `buttons` | `list<bool>` | Whether each button is down, in the order of the buttons of `haylen.input`: south, east, west, north, the shoulders, back, start, guide, the sticks and the four directions of the pad. |
| `axes` | `list<f32>` | Each axis in the order of `haylen.input`: the left and right sticks from -1 to 1, then the left and right triggers from 0 to 1. |
| `sensors` | `list<bool>` | Whether the gamepad has each motion sensor, in the order accelerometer, gyroscope and attitude. |
| `readings` | `list<bool>` | Whether each motion sensor that runs delivered the readings of this frame, in the same order. |
| `acceleration` | `vec3` | The acceleration with gravity in meters per second squared. |
| `rotationRate` | `vec3` | The rotation rate counterclockwise around each axis in radians per second. |
| `attitude` | `quat` | The unit quaternion that turns the axes of the gamepad into a frame whose z points up. |
| `fingers` | `list<struct<Finger>>` | The fingers on the touchpads of the gamepad. |

#### The struct `Gamepads.Pads` of platform

The slots of gamepads in a frame, which stay valid until the next poll.

| Field | Type | Description |
| --- | --- | --- |
| `slots` | `list<struct<Pad>>` | Each slot by its index, at most as many as `haylen.input` keeps. |

### `haylen.platform.TextInput`

A singleton service. The text input of the system, which edits the text field that the UI focuses, with the software keyboard and the input methods of the system, and hands back what the person types as the `textEdited` and `textAction` events of `haylen.platform.EventQueue`, the commands of its edit menu as `textCommand` and the values that it fills into the fields of a form as `textAutofilled`. Rectangles are in framebuffer pixels and text ranges count code points. The runtime of a platform provides it where the system has a text input of its own. The C++ layer calls it through `platform::TextInputClient` and implements it through `platform::TextInputProvider`.

Without a provider: This platform has no text input of its own, so the app types through the key and character events of the window.

In Lua: the module `haylen.ui` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `isNative()` | `bool` | `frame` | None | Whether a field of the system edits the text, so the UI leaves the characters and the editing keys to it. |
| `edit(field: struct<Field>)` | Nothing | `frame` | `unsupported` | Starts editing the field, or follows the field being edited when it moves or changes. |
| `finish()` | Nothing | `frame` | None | Ends editing and hides the keyboard. |
| `setVisibleFields(fields: list<struct<Field>>, tapSlop: f32)` | Nothing | `frame` | `unsupported` | Lists the text fields on the screen, so a system that opens its keyboard only inside a gesture of the person focuses its field as soon as one is tapped, and a system that fills the fields of a form fills those of the form at once, each as a `textAutofilled` event. Each field carries its current text, so the system reads what a form holds, also in a password field, and keeps it once the form is sent. A press taps a field only while it travels less than the slop. |
| `submitForm(form: u64)` | Nothing | `frame` | None | Tells the system that the person sent the form, so it offers to keep what the fields of the form hold, such as a new account. A system without such a service does nothing. |
| `showEditMenu(field: u64, target: rect, commands: list<enum<EditCommand>>)` | Nothing | `frame` | `unsupported` | Shows the edit menu of the system over the rectangle with the commands that the field offers, and the command that the person picks comes back as the `textCommand` event of `haylen.platform.EventQueue`. Paste is the exception: the system pastes into its own field, since it reads the clipboard without asking the person only for a paste that the person started in a control of the system, and the text comes back as the `textEdited` event. Fails with `unsupported` where the system has no such menu or shows none for the field, so the UI shows its own. |
| `hideEditMenu()` | Nothing | `frame` | None | Hides the edit menu of the system. |

#### The enum `TextInput.Keyboard` of platform

The keyboard that a field asks for.

| Value | Description |
| --- | --- |
| `text` | Text. |
| `multiline` | Text of several lines. |
| `number` | Digits. |
| `decimal` | Digits with a decimal separator. |
| `phone` | A phone number. |
| `email` | An email address. |
| `url` | An address of the web. |
| `search` | A search. |
| `password` | A password, which the field hides. |

#### The enum `TextInput.ReturnKey` of platform

What the return key of the keyboard reads.

| Value | Description |
| --- | --- |
| `default` | The return key of the system. |
| `done` | Done. |
| `go` | Go. |
| `next` | Next. |
| `search` | Search. |
| `send` | Send. |

#### The enum `TextInput.Capitalization` of platform

What the keyboard writes in capitals.

| Value | Description |
| --- | --- |
| `none` | Nothing. |
| `sentences` | The first letter of each sentence. |
| `words` | The first letter of each word. |
| `characters` | Every letter. |

#### The enum `TextInput.ContentType` of platform

What a field holds, so the system offers to fill it and to keep what the person typed, such as the accounts and the addresses of its password and autofill services.

| Value | Description |
| --- | --- |
| `none` | Nothing that the system fills. |
| `username` | The name or address that the person signs in with. |
| `password` | The password of an account. |
| `newPassword` | A new password, which the system may suggest and keep. |
| `oneTimeCode` | A code that the system received once, such as one of a message. |
| `email` | An email address. |
| `phone` | A phone number. |
| `name` | The full name of a person. |
| `givenName` | The given name of a person. |
| `familyName` | The family name of a person. |
| `streetAddress` | The street and number of an address. |
| `postalCode` | The postal code of an address. |
| `city` | The city of an address. |
| `country` | The country of an address. |
| `creditCardNumber` | The number of a payment card. |
| `creditCardExpiration` | The date when a payment card expires. |
| `creditCardSecurityCode` | The security code of a payment card. |
| `url` | An address of the web. |

#### The enum `TextInput.EditCommand` of platform

A command of the edit menu of the system.

| Value | Description |
| --- | --- |
| `cut` | Cuts the selection. |
| `copy` | Copies the selection. |
| `paste` | Pastes what the clipboard holds. |
| `selectAll` | Selects the whole text. |

#### The struct `TextInput.Field` of platform

A text field as the UI shows it. The revision grows whenever the UI itself changes the text or the selection, and the text input replaces its text only when the revision changes.

| Field | Type | Description |
| --- | --- | --- |
| `id` | `u64` | The id of the field, or 0 for the plain keyboard that the window opens. |
| `revision` | `u64` | The revision of the text and the selection. |
| `text` | `string` | The text in UTF-8. |
| `selectionStart` | `i32` | The first code point of the selection. |
| `selectionEnd` | `i32` | The code point after the selection, the start again for a caret. |
| `bounds` | `rect` | The field in framebuffer pixels. |
| `caret` | `rect` | The caret in framebuffer pixels. |
| `keyboard` | `enum<Keyboard>` | The keyboard that the field asks for. |
| `returnKey` | `enum<ReturnKey>` | What the return key reads. |
| `capitalization` | `enum<Capitalization>` | What the keyboard writes in capitals. |
| `autocorrect` | `bool` | Whether the keyboard on the screen offers corrections. |
| `maxLength` | `i32` | The most code points the field takes, or 0 without a limit. |
| `contentType` | `enum<ContentType>` | What the field holds, which the system fills and keeps. |
| `form` | `u64` | The form of the field, which the system fills and keeps together with the other fields of the form, or 0 for a field of no form. |
| `windowStart` | `i32` | The code point of the document where the text of the field starts, when the field shows a window of the paragraphs of a longer document, or 0 for a field that shows its whole text. |
| `choosing` | `bool` | Whether the UI shows a list of choices at the caret, such as the suggestions of a code editor, so the field sends the arrow keys up and down as `previousChoice` and `nextChoice` and the return and tab keys as `choose`, and the escape key as `cancel`, instead of acting on them. |

### `haylen.platform.Outputs`

A singleton service. The outputs of the app on the displays that do not show its window, such as a monitor, a TV or a projector, each a surface that the GPU device of the app draws into. The runtime posts `outputChanged` to `haylen.platform.EventQueue` for an output whenever its report changes: once it shows with its surface, when the surface resizes, goes away or comes back, and once it ends. The runtime of a platform provides it where the platform shows an app on other displays. The C++ layer calls it through `platform::OutputsClient` and implements it through `platform::OutputsProvider`.

Without a provider: This platform shows the app on the display of its window alone.

In Lua: the module `haylen.display` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `open(number: u32, display: string, options: struct<Options>)` | `string` | `frame` | `unsupported` | Opens an output on a display that does not show the window, which the platform announces with `outputChanged`, and returns the sentence that says why the platform cannot show it, or an empty text when it opens. |
| `close(number: u32)` | Nothing | `frame` | None | Closes an output that the app gave up or whose ending the engine read, which ends without another announcement. |
| `getReport(number: u32)` | `struct<Report>` | `frame` | None | Returns what the platform reports of an output, which keeps the surface of the last announcement until the engine reads the next one. |
| `prepareSurface(number: u32, native: struct<GpuSurface>)` | `struct<GpuSurface>` | `frame` | `unsupported` | Turns the surface of a display that a plugin provides into the surface that the GPU device of the app draws the output into, such as another drawable of the context of OpenGL ES for a window of Android, which the platform keeps for the output until `releaseSurface`. |
| `releaseSurface(number: u32)` | Nothing | `frame` | None | Lets go of what `prepareSurface` made for an output, once the GPU device let go of it. |
| `setExternalDisplays(value: bool)` | Nothing | `frame` | None | Lets the platform connect the external displays of the device to the app, as `window.externalDisplays` of `haylen.json` asks, where the platform connects them only for an app that declares it, such as an iPhone or an iPad of iOS 27 and later, which mirrors the app on them otherwise. |

#### The enum `Outputs.Ending` of platform

Why an output ended.

| Value | Description |
| --- | --- |
| `app` | The app closed it. |
| `person` | The person closed its window. |
| `disconnected` | Its display went away. |
| `unsupported` | The platform cannot show it, with the reason. |

#### The struct `Outputs.Options` of platform

How an output opens.

| Field | Type | Description |
| --- | --- | --- |
| `fullscreen` | `bool` | Whether the output covers its display, or on a desktop shows in a window of the size. |
| `size` | `vec2` | The size in points of the window of an output that does not cover its display. |
| `title` | `string` | The title of the window of the output. |
| `clearColor` | `color` | The color of the bars around what the app draws. |

#### The struct `Outputs.Report` of platform

What the platform reports of an output, which stays valid until the next call.

| Field | Type | Description |
| --- | --- | --- |
| `ended` | `bool` | Whether the output ended. |
| `ending` | `enum<Ending>` | Why an output that ended ended. |
| `reason` | `string` | The sentence that says why the platform cannot show an output that ended as `unsupported`. |
| `shown` | `bool` | Whether the output shows on its surface. |
| `surface` | `struct<GpuSurface>` | The surface of an output that shows. |
| `scale` | `f32` | The pixels in a point of the display of the output. |
| `placed` | `bool` | Whether the window of the output reached its place on its display. A window that has not yet still takes frames, since a window system such as Wayland places a window only once it showed one. |

### `haylen.platform.Window`

A singleton service. The window that the app draws into, as the platform shows it: the surface that the GPU device of each graphics API draws into, the size and scale of its framebuffer, fullscreen, the title, the cursor, the mode of the mouse, closing, whether an app may end itself, the splash screen, the halts of the debugger, focus, the screen saver, the frame rate and the pixel density cap. The engine keeps everything else of the window, such as the style it asked for, the orientation and the share of the text input. The runtime of every platform that shows an app provides it. The C++ layer calls it through `platform::WindowClient` and implements it through `platform::WindowProvider`.

Without a provider: This platform shows no window.

In Lua: the module `haylen.window` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `openFor(api: enum<gpu.Api>)` | Nothing | `frame` | `failed`, `unsupported` | Opens the window for a graphics API, or opens it again with what that API draws through, such as a context of OpenGL with its pixel format, a Metal layer, a canvas or the window of an Android activity. Fails with `failed` and a sentence when the system cannot make such a window, so the engine tries the next API. |
| `getApi()` | `enum<gpu.Api>` | `frame` | None | Returns the graphics API that the window is open for, or `none` while it is closed for every API. |
| `hasArea()` | `bool` | `frame` | None | Reads the size of the window again and returns whether its drawable has pixels to draw into, which a window that its system hides or minimizes may lack. The engine starts no device until it has. |
| `getSurface()` | `struct<GpuSurface>` | `frame` | `failed`, `unsupported` | Returns the surface that the device of the graphics API of the window draws into. Fails with `failed` and a sentence when the window system hands over no surface that the API draws into. |
| `isContextLost()` | `bool` | `frame` | None | Returns whether the window waits for its context to come back before a device can replace a lost one, which only a page does while the browser holds the WebGL2 context of its canvas lost. |
| `renewContext()` | Nothing | `frame` | `failed`, `unsupported` | Readies a new context of OpenGL, OpenGL ES or WebGL2 for the device that replaces a lost one, since a lost context takes no more commands: a new context on a desktop and on Android, and on a page the one context of the canvas, which the browser restored. A window of another graphics API keeps what it has. Fails with `failed` and a sentence when the system cannot make the context. |
| `closeSurface()` | Nothing | `frame` | None | Closes what the window opened for its graphics API, after a device of that API failed to start, so the engine opens it for the next API. |
| `getFramebufferSize()` | `vec2` | `frame` | None | Returns the size of the framebuffer of the window in pixels. |
| `getDpiScale()` | `f32` | `frame` | None | Returns the framebuffer pixels in each point of the window. |
| `isFullscreen()` | `bool` | `frame` | None | Returns whether the window fills its screen. |
| `enterFullscreen(target: struct<FullscreenTarget>, answer: callback<Answer>)` | Nothing | `frame` | `unsupported` | Fills the display of the target with the window, and answers once with `granted` once the window fills it, or with the state and the sentence that say why it cannot, such as a platform whose window stays on the display that shows it, in the mode that the system picks. The platform may answer during the call or later. |
| `leaveFullscreen(answer: callback<Answer>)` | Nothing | `frame` | None | Brings the window back from fullscreen, and answers once as `enterFullscreen` does. |
| `setTitle(value: string)` | Nothing | `frame` | None | Sets the title of the window. |
| `setCursor(value: enum<Cursor>)` | Nothing | `frame` | None | Shows the cursor over the window. |
| `setMouseMode(mode: enum<MouseMode>, options: struct<MouseModeOptions>, answer: callback<Answer>)` | Nothing | `frame` | `unsupported` | Puts the mouse in the mode, and answers once with `granted` or with the state and the sentence that say why the platform cannot keep it, which then keeps the mode before it. Every platform grants `normal`. |
| `canBeTransparent()` | `bool` | `frame` | None | Returns whether the window opened able to compose its alpha with what lies below it. |
| `isTakingFrames()` | `bool` | `frame` | None | Returns whether the window system takes a new frame of the window now. A Wayland compositor that still holds the frame callback of the last frame, or that suspends the window, takes none, and a frame then draws nothing while the app runs on. |
| `requestClose()` | Nothing | `frame` | None | Asks the window to close as its close button does, which the app hears before it closes. |
| `close()` | Nothing | `frame` | None | Closes the window at once, without asking the app, which ends the process of desktop apps. |
| `canQuit()` | `bool` | `frame` | None | Returns whether an app may end itself on the platform, which the apps of phones, TVs and web pages may not. |
| `endSplashScreen(fadeOutSeconds: f32)` | Nothing | `frame` | None | Takes the splash screen of the platform away over the seconds, once the app drew its first complete frame, and shows a window that opened hidden until then. |
| `pumpHaltedEvents()` | `bool` | `frame` | None | Keeps the platform responsive while the Lua debugger halts the frame thread: it processes the pending events of the window and the system, which reach the app only once it goes on, and returns whether the platform asks the frame to finish, such as a quit or a window that goes away. |
| `setFocusable(value: bool)` | Nothing | `frame` | None | Lets the window take the focus of the keyboard, or keeps it from taking it. |
| `suspendScreenSaver(answer: callback<Answer>)` | Nothing | `frame` | None | Keeps the screen on and the screen saver away while the app runs, and answers once with `granted` or with the state and the sentence that say why the platform cannot. |
| `resumeScreenSaver(answer: callback<Answer>)` | Nothing | `frame` | None | Lets the screen turn off and the screen saver start again, and answers once as `suspendScreenSaver` does. |
| `setFrameRate(framesPerSecond: i32)` | Nothing | `frame` | None | Paces the frames at the frames per second, or at every refresh of the display for 0. |
| `setMaxPixelDensity(cap: f32)` | Nothing | `frame` | None | Sizes the drawable of the window for the pixel density cap, or for every pixel of the display for 0, as `platform::PixelDensityCap` computes it. The engine then resizes the GPU device to the surface of the window. |

#### The enum `Window.Cursor` of platform

The cursor of the system that the pointer shows over the window.

| Value | Description |
| --- | --- |
| `default` | The cursor that the system shows by default. |
| `arrow` | An arrow. |
| `iBeam` | The bar of text. |
| `crosshair` | A crosshair. |
| `pointingHand` | A hand that points, over a link. |
| `resizeHorizontal` | Arrows to the left and the right. |
| `resizeVertical` | Arrows up and down. |
| `resizeDiagonalDown` | Arrows from the top left to the bottom right. |
| `resizeDiagonalUp` | Arrows from the bottom left to the top right. |
| `resizeAll` | Arrows in every direction. |
| `notAllowed` | A sign that the action is not allowed. |

#### The enum `Window.MouseMode` of platform

How the mouse behaves over the window.

| Value | Description |
| --- | --- |
| `normal` | A visible pointer that moves freely. |
| `hidden` | A hidden pointer that moves freely. |
| `locked` | A hidden pointer that stays in place and reports only its movement. |
| `confined` | A visible pointer that stays inside the window. |
| `confinedHidden` | A hidden pointer that stays inside the window. |

#### The struct `Window.FullscreenTarget` of platform

The display that a fullscreen covers and the exact mode that it runs it in, which the engine found among the displays of `haylen.platform.SystemDisplays`.

| Field | Type | Description |
| --- | --- | --- |
| `display` | `string` | The id of the display. |
| `exclusive` | `bool` | Whether the fullscreen runs the display in the mode of the other fields, or in the mode that the system picks. |
| `width` | `i32` | The width of the mode in pixels. |
| `height` | `i32` | The height of the mode in pixels. |
| `refreshRate` | `f32` | The refresh rate of the mode in hertz. |
| `scale` | `f32` | The pixels in a point of the mode. |

#### The struct `Window.MouseModeOptions` of platform

What a request of `setMouseMode` asks for besides the mode.

| Field | Type | Description |
| --- | --- | --- |
| `raw` | `bool` | Whether the mode `locked` reports the counts of the device without the acceleration of the system, which a platform without them answers with `unsupported`. |

### `haylen.platform.Sockets`

A singleton service. The TCP client of a platform whose apps open no connection of their own on the event loop of the engine, such as a console, which the sockets of the engine connect through instead. A port or a plugin provides it. The C++ layer calls it through `platform::SocketsClient` and implements it through `platform::SocketsProvider`.

Without a provider: This platform runs the sockets of the engine on the event loop of the engine.

In Lua: the module `haylen.net` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `connect(host: string, port: i32, options: struct<Options>, events: callback<Event>)` | `object<SocketConnection>` | `frame` | `invalid`, `failed`, `unsupported` | Opens a connection to a host and a port, and reports what happens to it through the callback on the frame thread until the connection closes or the one who opened it releases it. |

#### The enum `Sockets.EventKind` of platform

What happened to a connection.

| Value | Description |
| --- | --- |
| `opened` | The connection opened. |
| `received` | Bytes of the server arrived. |
| `ended` | The server ended its sending side, while the connection can still send. |
| `failed` | The connection failed, which a closed event follows. |
| `closed` | The connection ended, after which it reports nothing more. |

#### The enum `Sockets.Security` of platform

How a connection protects its bytes.

| Value | Description |
| --- | --- |
| `plain` | The connection carries the bytes as they are. |
| `tls` | The connection encrypts the bytes and checks the certificate and the name of the server. |
| `tlsUnverified` | The connection encrypts the bytes without checking the server, which only a test against a server of its own uses. |

#### The struct `Sockets.Options` of platform

How a connection opens.

| Field | Type | Description |
| --- | --- | --- |
| `security` | `enum<Security>` | How the connection protects its bytes. |
| `connectTimeout` | `f32` | The seconds within which the connection opens or fails, above 0. |
| `noDelay` | `bool` | Whether the connection sends small writes at once instead of gathering them. |

#### The struct `Sockets.Event` of platform

What happened to a connection, with what it carries.

| Field | Type | Description |
| --- | --- | --- |
| `kind` | `enum<EventKind>` | What happened. |
| `data` | `bytes` | The bytes that arrived, which stay valid while the callback runs. |
| `text` | `string` | The sentence of a failure, which stays valid while the callback runs. |

### `haylen.platform.FrameDriver`

A singleton service. Decides when the frames of the app start, which the runtime of every platform and of every port asks whenever the platform offers a frame: at each refresh that the display reports, such as the display link of Apple platforms, the Choreographer of Android and the animation frames of a page, or at each turn of a loop that waits on its own, such as the loop of the headless platform. The process provides the driver of the engine, which plays the offers that the frame rate of the app keeps, as `window.frameRate` of `haylen.json` and the app ask for, and advances each frame by the seconds that the offers measured since the frame before it. A plugin of the process wraps it to start the frames itself, such as a runtime of XR that waits for the frame of the headset and advances each frame by the period of its display, or a pacer of a studio that keeps a fixed step. The C++ layer calls it through `platform::FrameDriverClient` and implements it through `platform::FrameDriverProvider`.

In Lua: The frames start before any script of the frame runs, and scripts pick their frame rate with `window.frameRate`.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `setFrameRate(framesPerSecond: i32)` | Nothing | `frame` | None | Takes the frames per second that the app asks for, which the driver of the engine keeps by playing the offers that come a whole number of refreshes after the frame before. |
| `offer(time: f64, seconds: f64)` | `struct<Start>` | `frame` | None | Tells whether a frame starts at a frame that the platform offers and how many seconds it advances the app. A driver may hold the frame thread until its frame is due, as the frame loop of a runtime of XR does, and the platform plays the frame as soon as the call returns. |
| `getWaitSeconds(time: f64)` | `f64` | `frame` | None | Returns the seconds from a time until an offer may start the next frame, for a platform whose loop waits on its own instead of on the display. |

#### The struct `FrameDriver.Start` of platform

Whether a frame starts at the offer, and the seconds it advances the app.

| Field | Type | Description |
| --- | --- | --- |
| `plays` | `bool` | Whether a frame starts now. |
| `seconds` | `f64` | The seconds that the frame advances the app, which the driver of the engine adds up over the offers that played no frame. |

## The context procedural2d

The generators of 2D maps, which the built-in plugin `haylen.procedural2d` provides: caves, winding caves, dungeons of rooms, mazes, grids that follow the neighbors of a sample and the masks of autotiles, each a grid of cells that plugins of every language read, and the same seed always makes the same grid.

The Lua modules that bind the context through its clients, whose names follow the verbs of the Lua API: `haylen.procedural2d`.

#### The enum `DungeonMethod` of procedural2d

How a dungeon lays out its rooms.

| Value | Description |
| --- | --- |
| `bsp` | Splits the map in two again and again and puts one room in each part. |
| `placement` | Drops rooms at random free spots and joins them with a minimum spanning tree. |

#### The enum `MazeAlgorithm` of procedural2d

How a maze carves its passages. Every maze is perfect, so exactly one path joins any two cells.

| Value | Description |
| --- | --- |
| `backtracker` | The recursive backtracker, which makes long winding corridors. |
| `prim` | The algorithm of Prim, which makes many short dead ends. |
| `kruskal` | The algorithm of Kruskal, which makes many short dead ends. |

### `haylen.procedural2d.Generators2D`

A singleton service. Makes the grids of 2D maps. The cells of a grid that a call answers stay valid until the next call of the service. The C++ layer calls it through `procedural2d::Generators2DClient` and implements it through `procedural2d::Generators2DProvider`.

In Lua: the module `haylen.procedural2d` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `generateCave(options: struct<CaveOptions>)` | `struct<Grid>` | `frame` | `invalid`, `unsupported` | Grows a cave with a cellular automaton. |
| `generateWalk(options: struct<WalkOptions>)` | `struct<Grid>` | `frame` | `invalid`, `unsupported` | Carves winding caves with random walkers. |
| `generateDungeon(rooms: sink<Room>, options: struct<DungeonOptions>)` | `struct<Grid>` | `frame` | `invalid`, `unsupported` | Lays out the rooms of a dungeon joined by corridors. |
| `generateMaze(options: struct<MazeOptions>)` | `struct<Grid>` | `frame` | `invalid`, `unsupported` | Carves a perfect maze and draws it as `2 * columns + 1` by `2 * rows + 1` cells, where the cell of the column `x` and the row `y` of the maze lies at `2x + 1` and `2y + 1`. |
| `collapse(sample: struct<Grid>, options: struct<CollapseOptions>)` | `struct<Grid>` | `frame` | `invalid`, `failed`, `unsupported` | Fills a grid with the tiles of a sample, so every pair of neighbors is a pair that the sample holds and each tile appears about as often as in the sample. It fails with `failed` when every attempt ran into a contradiction. |
| `autotile(terrain: struct<Grid>, options: struct<AutotileOptions>)` | `struct<Grid>` | `frame` | `invalid`, `unsupported` | Gives every cell of one terrain the variant of its neighbors of the same terrain, from 0 to 15 for the sides or from 0 to 46 for a blob set, and every other cell -1. |

#### The struct `Generators2D.Grid` of procedural2d

A grid of cells by rows, where the maps of walls hold 1 for walls and 0 for floors.

| Field | Type | Description |
| --- | --- | --- |
| `width` | `i32` | The columns of the grid. |
| `height` | `i32` | The rows of the grid. |
| `cells` | `list<i32>` | The value of each cell, row after row from the top left. |

#### The struct `Generators2D.CaveOptions` of procedural2d

How a cellular automaton grows a cave: random walls smoothed by counting the walls around each cell.

| Field | Type | Description |
| --- | --- | --- |
| `width` | `i32` | The columns of the cave. |
| `height` | `i32` | The rows of the cave. |
| `fillChance` | `f32` | The chance from 0 to 1 that a cell starts as a wall. |
| `steps` | `i32` | The steps that smooth the walls. |
| `birthLimit` | `i32` | The walls among its eight neighbors that turn a floor into a wall. |
| `survivalLimit` | `i32` | The walls among its eight neighbors that keep a wall. |
| `solidBorder` | `bool` | Whether the outermost cells stay walls and the cells beyond the grid count as walls. |
| `seed` | `u64` | The seed of the random numbers. |

#### The struct `Generators2D.WalkOptions` of procedural2d

How random walkers carve winding caves from the center until a share of the map is open. The outermost cells stay walls.

| Field | Type | Description |
| --- | --- | --- |
| `width` | `i32` | The columns of the map, at least 3. |
| `height` | `i32` | The rows of the map, at least 3. |
| `coverage` | `f32` | The share of the cells inside the border to open. |
| `walkers` | `i32` | The walkers, at least 1. |
| `maxSteps` | `i32` | The steps of every walker together after which the walk stops early. |
| `seed` | `u64` | The seed of the random numbers. |

#### The struct `Generators2D.DungeonOptions` of procedural2d

How a dungeon lays out rooms joined by corridors, so every room reaches every other one.

| Field | Type | Description |
| --- | --- | --- |
| `method` | `enum<DungeonMethod>` | How the rooms are laid out. |
| `width` | `i32` | The columns of the map. |
| `height` | `i32` | The rows of the map. |
| `minimumRoomSize` | `i32` | The smallest side of a room. |
| `maximumRoomSize` | `i32` | The largest side of a room. |
| `minimumLeafSize` | `i32` | The smallest side of a part that `bsp` splits no further than twice of. |
| `maximumRooms` | `i32` | The most rooms that `placement` drops. |
| `roomAttempts` | `i32` | The positions that `placement` tries. |
| `padding` | `i32` | The wall cells that keep a room from its part and from other rooms. |
| `seed` | `u64` | The seed of the random numbers. |

#### The struct `Generators2D.Room` of procedural2d

A room of a dungeon, in cells.

| Field | Type | Description |
| --- | --- | --- |
| `x` | `i32` | The column of the left side of the room. |
| `y` | `i32` | The row of the top side of the room. |
| `width` | `i32` | The columns of the room. |
| `height` | `i32` | The rows of the room. |

#### The struct `Generators2D.MazeOptions` of procedural2d

How a maze is carved.

| Field | Type | Description |
| --- | --- | --- |
| `columns` | `i32` | The columns of cells of the maze, at least 1. |
| `rows` | `i32` | The rows of cells of the maze, at least 1. |
| `algorithm` | `enum<MazeAlgorithm>` | How the passages are carved. |
| `seed` | `u64` | The seed of the random numbers. |

#### The struct `Generators2D.CollapseOptions` of procedural2d

How a grid follows the neighbors of a sample, the simple tiled model of wave function collapse.

| Field | Type | Description |
| --- | --- | --- |
| `width` | `i32` | The columns of the grid. |
| `height` | `i32` | The rows of the grid. |
| `periodic` | `bool` | Whether the sample and the grid also pair the cells across opposite edges, so the grid tiles. |
| `attempts` | `i32` | The attempts before the grid gives up on a contradiction. |
| `seed` | `u64` | The seed of the random numbers. |

#### The struct `Generators2D.AutotileOptions` of procedural2d

How the cells of one terrain turn into the variants of an autotile.

| Field | Type | Description |
| --- | --- | --- |
| `value` | `i32` | The value of the cells of the terrain that take a variant. |
| `corners` | `bool` | Whether the variants also look at the corners, as the 47 tiles of a blob set do, instead of the 16 of the four sides. |
| `edgesMatch` | `bool` | Whether the cells beyond the grid count as the terrain. |

## The context scenes

The scenes of the engine, which the built-in plugin `haylen.scenes` provides: the stack of the screens of the app, such as a menu or a level, which changes through one pipeline that loads the next scene, plays the transition and enters it, and the types of scenes that plugins add by name. The scenes on top hear the stages of the frame with the hooks named after them.

#### The enum `Outcome` of scenes

How a change of the stack ended.

| Value | Description |
| --- | --- |
| `completed` | The change happened. |
| `dropped` | A clear of the stack, or the stop of the app, dropped the change before it happened. |
| `failed` | The next scene could not load. |

#### The enum `Direction` of scenes

The direction that an effect of a transition moves in, such as the side that a slide leaves through.

| Value | Description |
| --- | --- |
| `left` | Toward the left edge. |
| `right` | Toward the right edge. |
| `up` | Toward the top edge. |
| `down` | Toward the bottom edge. |
| `upLeft` | Toward the top left corner. |
| `upRight` | Toward the top right corner. |
| `downLeft` | Toward the bottom left corner. |
| `downRight` | Toward the bottom right corner. |

### `haylen.scenes.SceneType`

An interface. A type of scene that a plugin adds by name, whose hooks the engine calls for every scene of the type with the handle of the scene, through the states that every scene passes: it loads, enters, is covered while other scenes sit on top, exits and unloads. The C++ layer calls it through `scenes::SceneTypeClient` and implements it through `scenes::SceneTypeProvider`.

In Lua: the module `haylen.plugins` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `load(scene: handle<Scene>, parameters: variant)` | Nothing | `frame` | `failed` | Loads what the scene needs before it enters, while the transition covers the screen or before an effect that shows both scenes starts. A failure fails the load, which the change reports. |
| `enter(scene: handle<Scene>, parameters: variant)` | Nothing | `frame` | `failed` | The scene enters the stack with the parameters of the change. |
| `exit(scene: handle<Scene>)` | Nothing | `frame` | `failed` | The scene leaves the stack. |
| `unload(scene: handle<Scene>)` | Nothing | `frame` | `failed` | Releases what the scene loaded. Every scene that started loading unloads once, also after a failed load, so it releases a partial load too. |
| `pause(scene: handle<Scene>)` | Nothing | `frame` | `failed` | Another scene covers the scene. |
| `resume(scene: handle<Scene>)` | Nothing | `frame` | `failed` | The scenes that covered the scene left. |
| `fixedUpdate(scene: handle<Scene>, step: f32)` | Nothing | `frame` | `failed` | Takes one fixed step while the scene runs on top. |
| `update(scene: handle<Scene>, delta: f32)` | Nothing | `frame` | `failed` | Updates the scene once in each frame that updates the app while it runs on top. |
| `lateUpdate(scene: handle<Scene>, delta: f32)` | Nothing | `frame` | `failed` | Updates the scene once more after the plugins updated in the stage `haylen.stage.lateUpdate`. |
| `render(scene: handle<Scene>)` | Nothing | `frame` | `failed` | Draws the world of the scene in each view of the frame that shows it. |
| `ui(scene: handle<Scene>)` | Nothing | `frame` | `failed` | Draws the interface of the scene in each view of the frame that shows it, after the world. |

### `haylen.scenes.Scene`

An interface. A scene that its maker built whole with its hooks, such as a scene of scripts, which a service of scenes puts on its stack or preloads. The service of the engine takes back the scenes that the engine lends as they are. The C++ layer calls it through `scenes::SceneClient` and implements it through `scenes::SceneProvider`.

In Lua: Scripts hand the tables of their scenes to `haylen.scene`, which lends them to the service, so no script implements one.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `release()` | Nothing | `frame` | None | Lets go of the scene, which the service calls once it took the scene or refused it. |

### `haylen.scenes.Transition`

An interface. A transition that its maker built whole, the effect that draws it with the easing curve of its progress, such as a transition of scripts with an effect and a curve of its own. The service of the engine takes back the transitions that the engine lends as they are. The C++ layer calls it through `scenes::TransitionClient` and implements it through `scenes::TransitionProvider`.

In Lua: Scripts describe their transitions in the options of `haylen.scene`, which lends them to the service, so no script implements one.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `release()` | Nothing | `frame` | None | Lets go of the transition, which the service calls once it took the transition or refused it. |

### `haylen.scenes.LoadingView`

An interface. A view that its maker built whole, which shows while the next scene of a change loads, such as a view of scripts. The service of the engine takes back the views that the engine lends as they are. The C++ layer calls it through `scenes::LoadingViewClient` and implements it through `scenes::LoadingViewProvider`.

In Lua: Scripts give their loading views in the options of `haylen.scene`, which lends them to the service, so no script implements one.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `release()` | Nothing | `frame` | None | Lets go of the view, which the service calls once it took the view or refused it. |

### `haylen.scenes.EffectFactory`

An interface. Makes the effect of a transition that a change names, which a renderer or a plugin adds by name, such as the effects of the 2D renderer. The C++ layer calls it through `scenes::EffectFactoryClient` and implements it through `scenes::EffectFactoryProvider`.

In Lua: Scripts add their effects with `scene.addEffect`, which hands the service a factory that calls the function of the script.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `make(options: struct<Scenes.EffectOptions>)` | `object<Transition>` | `frame` | `failed`, `unsupported` | Makes the effect for the options of a change, lent as a transition whose easing curve the change replaces with its own. |

### `haylen.scenes.Scenes`

A singleton service. The stack of scenes of one engine. A change starts at the next update and plays its transition on real time, so it runs while the game is paused, and changes that the app asks for during a change wait for it in order. The C++ layer calls it through `scenes::ScenesClient` and implements it through `scenes::ScenesProvider`.

In Lua: the module `haylen.scene` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `push(type: string, options: struct<Change>)` | `handle<Scene>` | `frame` | `failed`, `invalid`, `notFound`, `stale`, `unsupported` | Loads a scene of a type and puts it on top of the stack, which covers the scene below. |
| `replace(type: string, options: struct<Change>)` | `handle<Scene>` | `frame` | `failed`, `invalid`, `notFound`, `stale`, `unsupported` | Loads a scene of a type and puts it in place of the scene on top of the stack. |
| `pop(options: struct<Change>)` | Nothing | `frame` | `failed`, `invalid`, `stale`, `unsupported` | Takes the scene on top off the stack, which uncovers the scene below. |
| `getOwner(scene: handle<Scene>)` | `owner` | `frame` | `stale` | Returns the owner that ends when the scene unloads, which owns the listeners, timers, tweens and jobs that the scene registers. |
| `getDepth()` | `u32` | `frame` | None | Counts the scenes of the stack. |
| `isTransitioning()` | `bool` | `frame` | None | Tells whether a change of the stack plays. |
| `pushScene(scene: object<Scene>, options: struct<Change>)` | Nothing | `frame` | `failed`, `invalid`, `notFound`, `stale`, `unsupported` | Puts a scene that its maker built whole on top of the stack, which covers the scene below, and loads it first when it is not loaded or preloaded. |
| `replaceScene(scene: object<Scene>, options: struct<Change>)` | Nothing | `frame` | `failed`, `invalid`, `notFound`, `stale`, `unsupported` | Puts a scene that its maker built whole in place of the scene on top of the stack, and loads it first when it is not loaded or preloaded. |
| `popTo(level: u32, options: struct<Change>)` | Nothing | `frame` | `failed`, `invalid`, `notFound`, `stale`, `unsupported` | Takes scenes off the stack from the top down until the level of scenes remains, and uncovers the scene left on top. A stack with that many scenes or fewer stays as it is. |
| `preload(scene: object<Scene>, options: struct<Change>)` | Nothing | `frame` | `failed`, `invalid`, `unsupported` | Starts loading a scene in the background, so a later push or replace of the scene takes it without loading it again. The callback of the options hears how the load ended. |
| `cancelPreload(scene: object<Scene>)` | Nothing | `frame` | `invalid`, `unsupported` | Unloads a preloaded scene that no change took, stopping its load when it still runs. |
| `isPreloaded(scene: object<Scene>)` | `bool` | `frame` | `unsupported` | Tells whether a scene is preloaded and no change took it yet. |
| `clear()` | Nothing | `frame` | `failed` | Removes every scene at once, from the top down, together with the scenes still leaving, loading or preloaded, and drops the changes that wait. |
| `getScene(index: u32)` | `object<Scene>` | `frame` | `failed` | Lends the scene at a position of the stack, counted from 0 at the bottom. |
| `getLoadingViewOpacity()` | `f32` | `frame` | None | Tells how much of the loading view of the change still shows, which falls from 1 to 0 while it fades out. |
| `makeEffect(name: string, options: struct<EffectOptions>)` | `object<Transition>` | `frame` | `failed`, `unsupported` | Makes the effect of a transition that a renderer or a plugin added by name, with the easing curve of a straight line. |

#### The struct `Scenes.Ended` of scenes

How a change of the stack ended.

| Field | Type | Description |
| --- | --- | --- |
| `outcome` | `enum<Outcome>` | How it ended. |
| `message` | `string` | The sentence of the error of a failed load, or an empty text. |

#### The struct `Scenes.Change` of scenes

How a change of the stack plays.

| Field | Type | Description |
| --- | --- | --- |
| `parameters` | `variant` | The value that the load and enter hooks of the next scene receive. |
| `transition` | `string` | The name of the effect of the transition, or an empty text for a change without one or whose `custom` transition gives it. |
| `seconds` | `f32` | How long the transition plays, on real time. |
| `easing` | `string` | The name of the easing curve of the transition, or an empty text for a straight line or for a `custom` transition, which has its own. |
| `custom` | `object<Transition>` | A transition that its maker built whole, which takes the place of `transition` and `easing` and which the service releases, or a null object. |
| `inputDuringChange` | `bool` | Whether the scenes and the action map hear input while the change plays, including the load of the next scene, which a change holds back without it. |
| `motionReduction` | `enum<core.MotionReduction>` | What the transition does while the system asks for reduced motion, which the change reads when it starts. |
| `owner` | `owner` | The owner whose end drops the callback of the change, or 0. |
| `ended` | `callback<Ended>` | The callback that hears how the change ended, or an empty callback. |

#### The struct `Scenes.Loading` of scenes

How the next scene of a push or a replace loads, which a caller chains to its change. A change without it loads without a view, unloads a replaced scene before the load and fades no view.

| Field | Type | Description |
| --- | --- | --- |
| `view` | `object<LoadingView>` | The view that shows while the next scene loads, which the service releases, or a null object for a change that shows the covered frame of the transition or the current scenes. |
| `delay` | `f32` | The seconds the load runs before the view shows. |
| `minimumTime` | `f32` | The seconds the view stays once it shows. |
| `fadeOut` | `f32` | The seconds the view takes to fade out into the covered frame of an effect that covers the screen, where 0 removes it at once. |
| `unloadBeforeLoad` | `bool` | Whether the replaced scene exits and unloads at full cover of an effect that covers the screen before the next scene loads, for a lower peak of memory, instead of staying until the next scene loaded. |

#### The struct `Scenes.EffectOptions` of scenes

How an effect of a transition draws.

| Field | Type | Description |
| --- | --- | --- |
| `direction` | `enum<Direction>` | The direction that the effect moves in. |
| `color` | `color` | The color that the effect fades through or fills with. |

### `haylen.scenes.SceneTypes`

A registry service. The types of scenes that plugins add by name, which `Scenes.push` and `Scenes.replace` make scenes of. The C++ layer calls it through `scenes::SceneTypesClient` and implements it through `scenes::SceneTypesProvider`.

In Lua: the module `haylen.plugins` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `add(name: string, type: object<SceneType>, owner: owner)` | `handle<SceneType>` | `frame` | `invalid`, `stale` | Adds a type of scene under an owner, whose end removes it. The name starts with the id of the plugin and a dot, such as `maps.Overview`. |
| `remove(type: handle<SceneType>)` | Nothing | `frame` | `stale` | Removes a type of scene. The scenes of the type that the stack holds keep their hooks until they unload. |

### `haylen.scenes.Effects`

A registry service. The effects of transitions that renderers and plugins add by name, which a change names in `transition` and `makeEffect` of `haylen.scenes.Scenes` makes. The C++ layer calls it through `scenes::EffectsClient` and implements it through `scenes::EffectsProvider`.

In Lua: the module `haylen.scene` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `add(name: string, factory: object<EffectFactory>, owner: owner)` | `handle<EffectFactory>` | `frame` | `invalid`, `stale` | Adds a factory of an effect under its name and an owner, whose end removes it. |
| `remove(factory: handle<EffectFactory>)` | Nothing | `frame` | `stale` | Removes an effect. |

### `haylen.scenes.Views`

A singleton service. The views that the frame of the engine renders, in order, each with the scenes that it shows and the image that it renders into, which the frame reads in every frame that draws and hands to the stages `haylen.stage.render` and `haylen.stage.ui` in the `view` of their context. The built-in plugin `haylen.scenes` provides it, and a plugin that runs the scenes of an app itself provides it in place of that plugin. Without a provider the frame renders one view, the current one, onto the screen. The C++ layer calls it through `scenes::ViewsClient` and implements it through `scenes::ViewsProvider`.

In Lua: The frame of the engine reads the views before the hooks of scripts render them, so no script provides or reads them.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `getCount()` | `u32` | `frame` | None | The number of views of the frame about to render. |
| `beginView(index: u32)` | `struct<View>` | `frame` | `invalid` | Opens a view for the stages that run once for each view, with the image that it renders into when it renders into one, until `endView`. |
| `endView(index: u32)` | Nothing | `frame` | `invalid` | Closes the view that `beginView` opened. |

#### The struct `Views.View` of scenes

One view of the frame.

| Field | Type | Description |
| --- | --- | --- |
| `index` | `u32` | The place of the view among the views of the frame, from 0. |
| `current` | `bool` | Whether the view holds the scenes that the app runs, which also draws the loading view, the drawing of the plugins and the interface that belongs to no scene. |
| `effect` | `bool` | Whether the view draws the effect of a transition before its scenes, onto the screen. |

## The context spatial2d

The spatial indexes of 2D, which the built-in plugin `haylen.spatial2d` provides: the dynamic tree of boxes, the spatial hash, the k-d tree of circles and the quadtree, which plugins of every language make, fill and query by their handles, each entry known by an id of the plugin.

The Lua modules that bind the context through its clients, whose names follow the verbs of the Lua API: `haylen.spatial2d`.

### `haylen.spatial2d.Indexes2D`

A singleton service. The spatial indexes of plugins, each one kept until it is released or its owner ends. The queries fill sinks from lists that each index keeps between calls, so queries that repeat allocate nothing. The C++ layer calls it through `spatial2d::Indexes2DClient` and implements it through `spatial2d::Indexes2DProvider`.

In Lua: the module `haylen.spatial2d` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `create(owner: owner, options: struct<Options>)` | `handle<Index2D>` | `frame` | `invalid`, `unsupported` | Makes an empty index of a structure, kept until it is released or the owner ends. |
| `release(index: handle<Index2D>)` | Nothing | `frame` | `stale` | Lets go of an index and its entries. |
| `set(index: handle<Index2D>, id: u64, bounds: rect)` | Nothing | `frame` | `invalid`, `stale` | Adds an entry with its bounds to a tree of boxes, a spatial hash or a quadtree, or moves an entry that it holds. |
| `setAll(index: handle<Index2D>, ids: list<u64>, bounds: list<rect>)` | Nothing | `frame` | `invalid`, `stale` | Sets every entry of a batch in order, as `set` does for each id with the bounds at the same place, and checks every entry before it sets any, so a batch with a wrong entry or with counts that differ changes nothing. |
| `setCircle(index: handle<Index2D>, id: u64, center: vec2, radius: f32)` | Nothing | `frame` | `invalid`, `stale` | Adds an entry with its circle to a k-d tree, or moves an entry that it holds, which takes effect when `build` runs. |
| `removeEntry(index: handle<Index2D>, id: u64)` | `bool` | `frame` | `stale` | Takes an entry out of an index, and returns whether the index held it. |
| `clear(index: handle<Index2D>)` | Nothing | `frame` | `stale` | Takes every entry out of an index. |
| `build(index: handle<Index2D>)` | Nothing | `frame` | `stale` | Builds a k-d tree again from its entries, in time proportional to n log n, so its changes take effect. Every other structure is always ready. |
| `getCount(index: handle<Index2D>)` | `u64` | `frame` | `stale` | Returns how many entries an index holds. |
| `query(index: handle<Index2D>, area: rect, entries: sink<Entry>)` | Nothing | `frame` | `invalid`, `stale` | Writes each entry whose bounds touch an area once, in ascending order of ids. A k-d tree changed since its last build fails with `invalid`, as every query of it does. |
| `queryCircle(index: handle<Index2D>, center: vec2, radius: f32, entries: sink<Entry>)` | Nothing | `frame` | `invalid`, `stale` | Writes each entry whose bounds touch a circle once, in ascending order of ids. |
| `queryPoint(index: handle<Index2D>, point: vec2, entries: sink<Entry>)` | Nothing | `frame` | `invalid`, `stale` | Writes each entry whose bounds hold a point once, in ascending order of ids. |
| `raycast(index: handle<Index2D>, from: vec2, to: vec2, limit: u32, hits: sink<Hit>)` | Nothing | `frame` | `invalid`, `stale` | Writes the entries that a segment crosses, by distance and then by id. |
| `nearest(index: handle<Index2D>, point: vec2, count: u32, maxDistance: f32, neighbors: sink<Neighbor>)` | Nothing | `frame` | `invalid`, `stale` | Writes the entries whose bounds lie within a distance of a point, closest first and then by id. |

#### The enum `Indexes2D.Structure` of spatial2d

The structure of an index.

| Value | Description |
| --- | --- |
| `aabbTree` | A dynamic tree of enlarged boxes, which suits many moving entries of any size over unbounded space. |
| `hashGrid` | A spatial hash of square cells, which suits many entries of similar size that move every frame. |
| `kdTree` | A balanced k-d tree of circles, which suits points that rarely change when nearest queries come most often, and whose changes take effect when `build` runs. |
| `quadTree` | A tree of quadrants over a fixed area, which suits entries of varied sizes spread over a known area. |

#### The struct `Indexes2D.Options` of spatial2d

How an index is made.

| Field | Type | Description |
| --- | --- | --- |
| `structure` | `enum<Structure>` | The structure of the index. |
| `margin` | `f32` | The margin that enlarges the box of each entry of a dynamic tree on every side, in units of the world. |
| `cellSize` | `f32` | The edge of every square cell of a spatial hash, in units of the world. |
| `area` | `rect` | The area of a quadtree, which its root quadrant covers. |
| `maxEntries` | `u32` | The entries that a quadrant of a quadtree holds before it splits, at least 1. |
| `maxDepth` | `u32` | The levels of quadrants below the root of a quadtree, from 0 to 16. |

#### The struct `Indexes2D.Entry` of spatial2d

An entry that a query found.

| Field | Type | Description |
| --- | --- | --- |
| `id` | `u64` | The id of the entry. |

#### The struct `Indexes2D.Hit` of spatial2d

Where a ray meets the bounds of an entry. Bounds are solid, so a ray that starts inside them hits at distance zero with a zero normal.

| Field | Type | Description |
| --- | --- | --- |
| `id` | `u64` | The id of the entry. |
| `point` | `vec2` | The point where the ray meets the bounds. |
| `normal` | `vec2` | The normal of the bounds at the point. |
| `distance` | `f32` | The distance from the origin of the ray to the point. |

#### The struct `Indexes2D.Neighbor` of spatial2d

An entry near a point.

| Field | Type | Description |
| --- | --- | --- |
| `id` | `u64` | The id of the entry. |
| `distance` | `f32` | The distance from the point to the bounds of the entry, 0 for bounds that hold the point. |

## The context spatial3d

The spatial indexes of 3D, which the built-in plugin `haylen.spatial3d` provides: the dynamic tree of boxes, the spatial hash, the k-d tree of spheres and the loose octree, which plugins of every language make, fill and query by their handles, each entry known by an id of the plugin, in meters.

The Lua modules that bind the context through its clients, whose names follow the verbs of the Lua API: `haylen.spatial3d`.

### `haylen.spatial3d.Indexes3D`

A singleton service. The spatial indexes of plugins, each one kept until it is released or its owner ends. The queries fill sinks from lists that each index keeps between calls, so queries that repeat allocate nothing. The C++ layer calls it through `spatial3d::Indexes3DClient` and implements it through `spatial3d::Indexes3DProvider`.

In Lua: the module `haylen.spatial3d` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `create(owner: owner, options: struct<Options>)` | `handle<Index3D>` | `frame` | `invalid`, `unsupported` | Makes an empty index of a structure, kept until it is released or the owner ends. |
| `release(index: handle<Index3D>)` | Nothing | `frame` | `stale` | Lets go of an index and its entries. |
| `set(index: handle<Index3D>, id: u64, bounds: box3d)` | Nothing | `frame` | `invalid`, `stale` | Adds an entry with its bounds to a tree of boxes, a spatial hash or an octree, or moves an entry that it holds. |
| `setAll(index: handle<Index3D>, ids: list<u64>, bounds: list<box3d>)` | Nothing | `frame` | `invalid`, `stale` | Sets every entry of a batch in order, as `set` does for each id with the bounds at the same place, and checks every entry before it sets any, so a batch with a wrong entry or with counts that differ changes nothing. |
| `setSphere(index: handle<Index3D>, id: u64, center: vec3, radius: f32)` | Nothing | `frame` | `invalid`, `stale` | Adds an entry with its sphere to a k-d tree, or moves an entry that it holds, which takes effect when `build` runs. |
| `removeEntry(index: handle<Index3D>, id: u64)` | `bool` | `frame` | `stale` | Takes an entry out of an index, and returns whether the index held it. |
| `clear(index: handle<Index3D>)` | Nothing | `frame` | `stale` | Takes every entry out of an index. |
| `build(index: handle<Index3D>)` | Nothing | `frame` | `stale` | Builds a k-d tree again from its entries, in time proportional to n log n, so its changes take effect. Every other structure is always ready. |
| `getCount(index: handle<Index3D>)` | `u64` | `frame` | `stale` | Returns how many entries an index holds. |
| `query(index: handle<Index3D>, area: box3d, entries: sink<Entry>)` | Nothing | `frame` | `invalid`, `stale` | Writes each entry whose bounds touch a box once, in ascending order of ids. A k-d tree changed since its last build fails with `invalid`, as every query of it does. |
| `querySphere(index: handle<Index3D>, center: vec3, radius: f32, entries: sink<Entry>)` | Nothing | `frame` | `invalid`, `stale` | Writes each entry whose bounds touch a sphere once, in ascending order of ids. |
| `queryPoint(index: handle<Index3D>, point: vec3, entries: sink<Entry>)` | Nothing | `frame` | `invalid`, `stale` | Writes each entry whose bounds hold a point once, in ascending order of ids. |
| `queryFrustum(index: handle<Index3D>, viewProjection: mat4, depthRange: enum<DepthRange>, entries: sink<Entry>)` | Nothing | `frame` | `invalid`, `stale` | Writes each entry whose bounds the frustum of a camera does not hold wholly outside once, in ascending order of ids, so a plugin culls what the camera cannot see. |
| `raycast(index: handle<Index3D>, from: vec3, to: vec3, limit: u32, hits: sink<Hit>)` | Nothing | `frame` | `invalid`, `stale` | Writes the entries that a segment crosses, by distance and then by id. |
| `nearest(index: handle<Index3D>, point: vec3, count: u32, maxDistance: f32, neighbors: sink<Neighbor>)` | Nothing | `frame` | `invalid`, `stale` | Writes the entries whose bounds lie within a distance of a point, closest first and then by id. |

#### The enum `Indexes3D.Structure` of spatial3d

The structure of an index.

| Value | Description |
| --- | --- |
| `aabbTree` | A dynamic tree of enlarged boxes, which suits many moving entries of any size over unbounded space. |
| `hashGrid` | A spatial hash of cubic cells, which suits many entries of similar size that move every frame. |
| `kdTree` | A balanced k-d tree of spheres, which suits points that rarely change when nearest queries come most often, and whose changes take effect when `build` runs. |
| `octree` | A loose octree over a fixed region, which suits entries of varied sizes spread over a known region, such as the objects of a level. |

#### The enum `Indexes3D.DepthRange` of spatial3d

The range of depth in clip space that a projection writes.

| Value | Description |
| --- | --- |
| `zeroToOne` | Depth from 0 to 1, as Metal, Direct3D, Vulkan and WebGPU take it. |
| `negativeOneToOne` | Depth from -1 to 1, as OpenGL and WebGL2 take it. |

#### The struct `Indexes3D.Options` of spatial3d

How an index is made.

| Field | Type | Description |
| --- | --- | --- |
| `structure` | `enum<Structure>` | The structure of the index. |
| `margin` | `f32` | The margin that enlarges the box of each entry of a dynamic tree on every side, in meters. |
| `cellSize` | `f32` | The edge of every cubic cell of a spatial hash, in meters. |
| `region` | `box3d` | The region of an octree, which its root node covers, with a volume. |
| `maxEntries` | `u32` | The entries that a node of an octree holds before it splits, at least 1. |
| `maxDepth` | `u32` | The levels of nodes below the root of an octree, from 0 to 16. |
| `looseness` | `f32` | How far each node of an octree reaches past its cell, in halves of the size of the cell on every side, from 0 to 4. |

#### The struct `Indexes3D.Entry` of spatial3d

An entry that a query found.

| Field | Type | Description |
| --- | --- | --- |
| `id` | `u64` | The id of the entry. |

#### The struct `Indexes3D.Hit` of spatial3d

Where a ray meets the bounds of an entry. Bounds are solid, so a ray that starts inside them hits at distance zero with a zero normal.

| Field | Type | Description |
| --- | --- | --- |
| `id` | `u64` | The id of the entry. |
| `point` | `vec3` | The point where the ray meets the bounds. |
| `normal` | `vec3` | The normal of the bounds at the point. |
| `distance` | `f32` | The distance from the origin of the ray to the point, in meters. |

#### The struct `Indexes3D.Neighbor` of spatial3d

An entry near a point.

| Field | Type | Description |
| --- | --- | --- |
| `id` | `u64` | The id of the entry. |
| `distance` | `f32` | The distance from the point to the bounds of the entry, 0 for bounds that hold the point. |

## The context storage

The files that the app keeps for the person, which the built-in plugin `haylen.storage` provides: the preferences of the app, the sections of the settings that subsystems and plugins keep in them, and the resume state, which brings the app back where it was after the system ended it in the background.

The Lua modules that bind the context through its clients, whose names follow the verbs of the Lua API: `haylen.storage`.

### `haylen.storage.SettingsSection`

An interface. A section of the settings that a subsystem or a plugin keeps for the person in the preferences of the app, under one key, such as the volumes of the audio buses. The section turns its state into JSON and back itself, so the storage knows nothing of it. The C++ layer calls it through `storage::SettingsSectionClient` and implements it through `storage::SettingsSectionProvider`.

In Lua: the module `haylen.preferences` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `capture(stored: string)` | `string` | `frame` | `invalid`, `failed` | Returns the JSON text of the object that the preferences hold under the key, an empty object when they hold none, with the state of the section written into it. Keys that the section does not own stay as they are, since the app may keep its own keys there. |
| `apply(stored: string)` | Nothing | `frame` | `invalid`, `failed` | Sets the state of the section from the object that the preferences hold under the key. |

### `haylen.storage.SaveBackend`

An interface. A store of the save slots of the app outside the device, such as the cloud saves of a platform or of a service, which a plugin adds to `haylen.storage.SaveBackends` and which the app pushes slots to and pulls them from. A slot travels as the bytes of its file, which hold its revision, its time and a checksum, so the backend stores them as they are. Each call answers once through its callback on the frame thread, and later than the call or within it. The C++ layer calls it through `storage::SaveBackendClient` and implements it through `storage::SaveBackendProvider`.

In Lua: Scripts push and pull the slots of the app through the backends of plugins with `storage.pushSlotAsync` and `storage.pullSlotAsync`, and move slots to a server of their own with `storage.exportSlot` and `storage.importSlot`.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `uploadSlot(slot: string, bytes: bytes, done: callback<Done>)` | Nothing | `frame` | `failed` | Stores the bytes of a slot, replacing what the backend held under its name. |
| `downloadSlot(slot: string, done: callback<Downloaded>)` | Nothing | `frame` | `failed` | Reads the bytes of a slot. |
| `removeSlot(slot: string, done: callback<Done>)` | Nothing | `frame` | `failed` | Removes a slot, which answers without a failure when the backend did not hold it. |
| `listSlots(done: callback<Listed>)` | Nothing | `frame` | `failed` | Lists the slots that the backend holds. |

#### The struct `SaveBackend.Done` of storage

The answer of a call that returns nothing.

| Field | Type | Description |
| --- | --- | --- |
| `message` | `string` | Empty when the call worked, or the sentence that says why it failed, such as a player who is not signed in. |

#### The struct `SaveBackend.Downloaded` of storage

The answer of a download.

| Field | Type | Description |
| --- | --- | --- |
| `found` | `bool` | Whether the backend holds the slot. |
| `bytes` | `bytes` | The bytes of the slot as an upload gave them, which stay valid for the call of the callback alone. |
| `message` | `string` | Empty when the call worked, or the sentence that says why it failed, such as a player who is not signed in. |

#### The struct `SaveBackend.Listed` of storage

The answer of a listing.

| Field | Type | Description |
| --- | --- | --- |
| `slots` | `variant` | The list of the names of the slots that the backend holds. |
| `message` | `string` | Empty when the call worked, or the sentence that says why it failed, such as a player who is not signed in. |

### `haylen.storage.Preferences`

A singleton service. The preferences of the app, one JSON object whose keys are dotted paths into nested objects, such as `audio.volume.music`. Changes reach the disk when the app goes to the background and when it stops, on the I/O pool. The C++ layer calls it through `storage::PreferencesClient` and implements it through `storage::PreferencesProvider`.

In Lua: the module `haylen.preferences` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `get(key: string)` | `string` | `frame` | `invalid` | Returns the JSON text of the value of a key, which is `null` for a key that the preferences do not hold. |
| `set(key: string, value: string)` | Nothing | `frame` | `invalid` | Sets the value of a key, creating the objects of its path, or removes the key for `null`. |
| `remove(key: string)` | `bool` | `frame` | `invalid` | Removes a key and answers whether the preferences held it. |
| `has(key: string)` | `bool` | `frame` | `invalid` | Returns whether the preferences hold a key. |
| `getValues()` | `string` | `frame` | `failed` | Returns the JSON text of every preference, one object of nested objects. |
| `clear()` | Nothing | `frame` | `failed` | Removes every preference. |
| `isDirty()` | `bool` | `frame` | None | Returns whether the preferences changed since they last reached the disk, or their last write failed. |
| `save()` | Nothing | `frame` | `failed` | Writes the preferences to the disk at once and waits until they are durable, for a change that must survive a crash right after it. |
| `load()` | Nothing | `frame` | `failed` | Reads the preferences from the disk again, dropping the changes that did not reach it, and fails for a damaged file, whose preferences start empty. |

### `haylen.storage.SettingsSections`

A registry service. The sections of the settings that subsystems and plugins keep in the preferences. Capturing the settings asks every section for its state, and applying them hands every section what the preferences hold under its key. The C++ layer calls it through `storage::SettingsSectionsClient` and implements it through `storage::SettingsSectionsProvider`.

In Lua: the module `haylen.preferences` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `add(key: string, section: object<SettingsSection>, owner: owner)` | `handle<SettingsSection>` | `frame` | `invalid`, `stale` | Adds a section under a key of the preferences while its owner lasts. |
| `remove(section: handle<SettingsSection>)` | Nothing | `frame` | `stale` | Removes a section, whose key the preferences keep with what it last captured. |
| `capture()` | Nothing | `frame` | `invalid`, `failed` | Stores the state of every section in the preferences under its key, which reach the disk on their next save. Every key is checked before any section runs, so a key that holds no object leaves the preferences as they were. |
| `apply()` | Nothing | `frame` | `invalid`, `failed` | Hands every section what the preferences hold under its key, with the same check as `capture`. |

### `haylen.storage.ResumeStore`

A singleton service. The state that brings the app back where it was after the system ended it in the background, as mobile systems do to free memory, in named sections such as `app`, which the scripts keep, and `navigation`, which the navigation of the interface keeps. The built-in store writes each section to the user storage when the app goes to the background and removes it when the app comes back or stops, and keeps it across a restart, so only a launch after the system ended the app, or a restart, finds it. A plugin that provides this service keeps the state elsewhere, such as in the storage of a platform. The C++ layer calls it through `storage::ResumeStoreClient` and implements it through `storage::ResumeStoreProvider`.

In Lua: the module `haylen.storage` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `keep(section: string, value: string)` | Nothing | `frame` | `invalid` | Keeps the state of a section for the next time the app goes to the background, or forgets it for an empty text. |
| `getRestored(section: string)` | `struct<Restored>` | `frame` | `invalid` | Returns what the launch found of a section from the run before, which stays the same for the whole run. |

#### The struct `ResumeStore.Restored` of storage

What the launch found of a section from the run before.

| Field | Type | Description |
| --- | --- | --- |
| `value` | `string` | The JSON text of the state, which is empty when the run before left none. |
| `age` | `f64` | How many seconds ago the app went to the background with the state. |

### `haylen.storage.SharedContainer`

A singleton service. The folders of the app groups, which the apps of one developer and their extensions, such as a widget, share, so each reads what the others wrote. The runtime of every platform provides it: the container of the application group on Apple platforms, a folder of the app that its own extensions and services share on Android, a folder of each group under the data folder of the user on Windows and Linux, which every app of the user that names the group shares, and a database of each group in the origin of the page on the web, which the apps of one site share. The C++ layer calls it through `storage::SharedContainerClient` and implements it through `storage::SharedContainerProvider`.

Without a provider: This platform keeps no folders of app groups, so the app shares no files with other apps.

In Lua: the module `haylen.storage` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `getFolder(group: string)` | `string` | `frame` | `invalid`, `denied`, `failed`, `unsupported` | Answers the folder of an app group, which the platform creates when it is missing. A platform that keeps the group from the app, such as an Apple app without the group among its application groups or a web page that did not load the database of the group, answers `denied` with the sentence that says what the app lacks. |

### `haylen.storage.SaveBackends`

A registry service. The stores of the save slots outside the device that plugins add by name, which the app names when it pushes and pulls its slots. The C++ layer calls it through `storage::SaveBackendsClient` and implements it through `storage::SaveBackendsProvider`.

In Lua: the module `haylen.storage` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `add(name: string, backend: object<SaveBackend>, owner: owner)` | `handle<SaveBackend>` | `frame` | `invalid`, `stale` | Adds a backend under a name until its owner ends or it is removed. |
| `remove(backend: handle<SaveBackend>)` | Nothing | `frame` | `stale` | Removes a backend, and a push or a pull that waits for its answer fails with a sentence that names the backend. |
| `find(name: string)` | `object<SaveBackend>` | `frame` | `notFound` | Finds a backend by its name. |

## The context text

The text of the engine: the formats of the font files that fonts read, the shapers that turn the letters of a run into the glyphs of a font, the language segmenters that change the scripts, the characters and the line breaks of text by the rules of a language, and the families of the font library that names find.

### `haylen.text.FontFace`

An interface. One face of a font file whose format holds its glyphs in a way of its own, which a `FontFormat` opens. Every length is in font units, with y pointing up from the baseline, and the glyph 0 is the glyph of missing characters. Any thread calls a face, so what it holds never changes, and the engine lets it go once with `release`. The C++ layer calls it through `text::FontFaceClient` and implements it through `text::FontFaceProvider`.

In Lua: Faces draw their glyphs on the threads of the workers, where Lua never runs, and scripts load the fonts of every format through `haylen.assets`.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `getMetrics()` | `struct<Metrics>` | `any` | `failed` | Returns the size of the face and the heights of its lines. |
| `findGlyph(codePoint: char)` | `u32` | `any` | `failed` | Returns the glyph of a code point, or 0 for a code point that the face lacks. |
| `measure(glyph: u32)` | `struct<Glyph>` | `any` | `failed` | Measures a glyph. |
| `drawOutline(glyph: u32, segments: sink<Segment>)` | Nothing | `any` | `failed` | Writes the segments of the outline of a glyph into the sink in order, each contour from its `move`. |
| `paint(glyph: u32, width: i32, height: i32, target: view)` | Nothing | `any` | `failed` | Paints a colored glyph so its box fills an image, in RGBA8 pixels of sRGB with straight alpha from the top row. The engine asks for each size that the glyph draws at. |
| `release()` | Nothing | `any` | None | Lets the face go, after which nothing calls it. |

#### The enum `FontFace.Curve` of text

What a segment of an outline draws from the end of the segment before it.

| Value | Description |
| --- | --- |
| `move` | Starts a contour at `to`, which closes with a line back to its start. |
| `line` | A straight line to `to`. |
| `quadratic` | A quadratic curve with the control point `first` to `to`. |
| `cubic` | A cubic curve with the control points `first` and `second` to `to`. |

#### The struct `FontFace.Metrics` of text

The size of the face and the heights of its lines.

| Field | Type | Description |
| --- | --- | --- |
| `unitsPerEm` | `i32` | The height of the em square in font units, from 1 to 65536. |
| `glyphCount` | `u32` | How many glyphs the face holds, at least 1. |
| `ascender` | `i32` | How far a line reaches above the baseline. |
| `descender` | `i32` | How far a line reaches below the baseline, negative below it and under the ascender. |
| `lineGap` | `i32` | The room between two lines. |

#### The struct `FontFace.Glyph` of text

The measures of a glyph.

| Field | Type | Description |
| --- | --- | --- |
| `advance` | `i32` | How far the pen moves after the glyph. |
| `left` | `i32` | The left edge of the box of what the glyph draws. |
| `bottom` | `i32` | The bottom edge of the box. |
| `right` | `i32` | The right edge of the box, equal to the left one for a glyph that draws nothing, such as a space. |
| `top` | `i32` | The top edge of the box. |
| `colored` | `bool` | Whether the glyph draws in its own colors through `paint`, such as an emoji, instead of the outline in the color of the text. |

#### The struct `FontFace.Segment` of text

One segment of an outline.

| Field | Type | Description |
| --- | --- | --- |
| `curve` | `enum<Curve>` | What the segment draws. |
| `to` | `vec2` | Where the segment ends. |
| `first` | `vec2` | The first control point of a curve. |
| `second` | `vec2` | The second control point of a cubic curve. |

### `haylen.text.FontFormat`

An interface. Reads the font files of one format, such as a packed web font or a font of drawn emoji, which `FontFormats` holds. A format either unpacks its files into the bytes of an OpenType font, which the engine reads as any font, or opens a face of its own. Any thread calls a format, so it keeps no state of a file. The C++ layer calls it through `text::FontFormatClient` and implements it through `text::FontFormatProvider`.

In Lua: Formats read files on the threads of the workers, where Lua never runs, and scripts load the fonts of every format through `haylen.assets`.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `listExtensions(extensions: sink<Extension>)` | Nothing | `any` | None | Writes the extensions of the files of the format into the sink. |
| `recognizes(file: bytes)` | `bool` | `any` | `failed` | Tells from the bytes of a file whether the format reads it. |
| `getKind(file: bytes)` | `enum<Kind>` | `any` | `failed` | Tells what the format makes of a file that it recognized. |
| `unpack(file: bytes, chunks: sink<Chunk>)` | Nothing | `any` | `failed`, `unsupported` | Writes the bytes of the OpenType font that a file of the kind `openType` packs into the sink, in order, failing with `failed` for data that does not unpack. |
| `open(file: bytes, index: u32)` | `object<FontFace>` | `any` | `failed`, `unsupported` | Opens a face of a file of the kind `face`, failing with `failed` for data that does not read or for a face that the file lacks. |

#### The enum `FontFormat.Kind` of text

What a format makes of a file.

| Value | Description |
| --- | --- |
| `openType` | The bytes of a TrueType or OpenType font or collection, which `unpack` writes. |
| `face` | A face of the format, which `open` returns. |

#### The struct `FontFormat.Extension` of text

One extension of the files of the format.

| Field | Type | Description |
| --- | --- | --- |
| `text` | `string` | The extension in lowercase with its dot, such as `.woff2`. |

#### The struct `FontFormat.Chunk` of text

The next bytes of an unpacked font.

| Field | Type | Description |
| --- | --- | --- |
| `data` | `bytes` | The bytes, which stay valid during the call of the sink. |

### `haylen.text.LanguageSegmenter`

An interface. Changes how the engine splits text, by the rules of a language that Unicode leaves to a dictionary, such as where the words of Khmer or Lao break, which `LanguageSegmenters` holds. Each function gets what the engine and the segmenters added before found, and either returns false to leave it as it is or writes the whole list that replaces it and returns true. Every place is an offset in bytes of the UTF-8 text, at the start of a code point. The C++ layer calls it through `text::LanguageSegmenterClient` and implements it through `text::LanguageSegmenterProvider`.

In Lua: the module `haylen.text` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `segmentScripts(text: string, found: list<struct<ScriptRun>>, runs: sink<ScriptRun>)` | `bool` | `frame` | `failed`, `unsupported` | Changes the scripts of the runs of a paragraph, which pick the rules of its shaping. The runs that the segmenter writes cover the whole text in order. |
| `segmentCharacters(text: string, found: list<struct<CharacterStart>>, starts: sink<CharacterStart>)` | `bool` | `frame` | `failed`, `unsupported` | Changes where the characters of a paragraph start. |
| `segmentLines(text: string, language: string, found: list<struct<LineBreak>>, breaks: sink<LineBreak>)` | `bool` | `frame` | `failed`, `unsupported` | Changes where the lines of a paragraph may break. |

#### The enum `LanguageSegmenter.BreakKind` of text

What a line may do at a place of the text.

| Value | Description |
| --- | --- |
| `overflow` | The line breaks there only when the word around the place is wider than a whole line. |
| `allowed` | The line may break there. |
| `mandatory` | The line ends there. |

#### The struct `LanguageSegmenter.ScriptRun` of text

A part of the text in one script.

| Field | Type | Description |
| --- | --- | --- |
| `from` | `u32` | The offset of the start of the run. |
| `to` | `u32` | The offset of the end of the run, where the next one starts. |
| `script` | `string` | The four letters of the ISO 15924 tag of the script, such as `Latn` or `Khmr`. |

#### The struct `LanguageSegmenter.CharacterStart` of text

Where a character that a person sees starts, a letter with its marks or a whole emoji sequence, which a caret and a cut never split.

| Field | Type | Description |
| --- | --- | --- |
| `offset` | `u32` | The offset of the start. |

#### The struct `LanguageSegmenter.LineBreak` of text

A place where a line may end and the next one start.

| Field | Type | Description |
| --- | --- | --- |
| `offset` | `u32` | The offset of the first byte of the next line. |
| `kind` | `enum<BreakKind>` | What the line may do there. |

### `haylen.text.Shaper`

An interface. Turns the letters of runs of text into the glyphs of a font, in place of the shaper of the engine, which `Shapers` holds, such as a shaper of a script with rules of its own or one that uses the text system of the platform. The C++ layer calls it through `text::ShaperClient` and implements it through `text::ShaperProvider`.

In Lua: A shaper reads the tables of a font file for every run of text, which is the work of native code, and scripts change how text splits through `text.addLanguageSegmenter`.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `shape(font: struct<Font>, run: struct<Run>, glyphs: sink<Glyph>)` | `bool` | `frame` | `failed`, `unsupported` | Shapes a run, writing its glyphs into the sink from left to right as they show, or returns false to leave the run to the shaper added before, and in the end to the engine. |
| `releaseFont(font: u64)` | Nothing | `frame` | None | Tells that a font ended or read another file, so the shaper lets go of what it kept under its id, if it kept anything. |

#### The struct `Shaper.Font` of text

The font that draws a run.

| Field | Type | Description |
| --- | --- | --- |
| `id` | `u64` | The id of the font, which no other font of the app takes, so a shaper keeps what it read of the file under it until `releaseFont`. |
| `file` | `bytes` | The bytes of the font: the OpenType font or collection that the engine reads, or the file as it is for a font of a format with faces of its own. They stay where they are until `releaseFont`. |
| `face` | `u32` | The index of the face from 0 in a file of several faces. |
| `unitsPerEm` | `u32` | The height of the em square in font units. |
| `glyphCount` | `u32` | How many glyphs the font holds. |

#### The struct `Shaper.Run` of text

A run of text in one script, language and direction, inside its paragraph.

| Field | Type | Description |
| --- | --- | --- |
| `text` | `list<u32>` | The code points of the paragraph, whose letters around the run give its ends their joining forms. |
| `begin` | `u32` | The index of the first code point of the run. |
| `end` | `u32` | The index after the last code point of the run. |
| `script` | `u32` | The ISO 15924 tag of the script, its four letters from the highest byte down. |
| `language` | `string` | The language tag that the text was given, or an empty text without one. |
| `rightToLeft` | `bool` | Whether the run reads from right to left. |
| `ligatures` | `bool` | Whether letters may join into ligatures, which code never does. |

#### The struct `Shaper.Glyph` of text

A glyph of a shaped run, with its lengths in font units and y pointing up.

| Field | Type | Description |
| --- | --- | --- |
| `glyph` | `u32` | The index of the glyph in the font. |
| `cluster` | `u32` | The index of the first code point that the glyph draws, inside the run, which every glyph of the same letters shares. |
| `advance` | `f32` | How far the pen moves after the glyph. |
| `offset` | `vec2` | Where the glyph sits from the pen. |

### `haylen.text.FontFamilies`

A singleton service. The families of fonts that names find, in a theme, a `[font]` tag of rich text and a draw. The name `default` is the family that text without a font draws with, and `monospace` the one of code, and a plugin replaces either of them, as it replaces any family, by adding a family under its name. The C++ layer calls it through `text::FontFamiliesClient` and implements it through `text::FontFamiliesProvider`.

In Lua: Scripts add families with `graphics.addFontFamily`, whose families hold fonts of Lua.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `add(name: string, family: struct<Family>, owner: owner)` | `handle<Family>` | `frame` | `failed`, `invalid`, `stale`, `unsupported` | Loads the fonts of a family and adds it under a name until its owner ends or it is removed. The family added last under a name answers, and the one before it answers again once it ends. The fonts are on the device, since the call never waits for the network. |
| `remove(family: handle<Family>)` | Nothing | `frame` | `stale` | Removes a family. |

#### The struct `FontFamilies.Family` of text

The fonts of a family, each the path of a font asset, such as `@brand-kit/fonts/text.ttf`, or an empty text for a face that the family lacks, which the engine draws from a face it has.

| Field | Type | Description |
| --- | --- | --- |
| `regular` | `string` | The regular face, which every family needs. |
| `bold` | `string` | The bold face. |
| `italic` | `string` | The italic face. |
| `boldItalic` | `string` | The bold italic face. |
| `mono` | `string` | The face of code, whose letters share one width. |
| `fallbacks` | `list<string>` | The fonts that draw what the faces lack, in order. |
| `withoutSystemFonts` | `bool` | Whether the fonts of the system stay out of the family, which otherwise draw what none of its fonts holds. |

### `haylen.text.FontFormats`

A registry service. The formats of font files, which every font that the engine reads goes through, the fonts of the system included, starting with the format of the engine, of TrueType and OpenType fonts and collections. A file that a format of a plugin recognizes reads through it before the engine, the format added last first. The C++ layer calls it through `text::FontFormatsClient` and implements it through `text::FontFormatsProvider`.

In Lua: Formats read files on the threads of the workers, where Lua never runs, and scripts load the fonts of every format through `haylen.assets`.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `add(format: object<FontFormat>, owner: owner)` | `handle<FontFormat>` | `frame` | `invalid`, `stale` | Adds a format until its owner ends or it is removed. |
| `remove(format: handle<FontFormat>)` | Nothing | `frame` | `stale` | Removes a format. The fonts that it opened stay. |

### `haylen.text.LanguageSegmenters`

A registry service. The language segmenters, which change what the Unicode rules of the engine find in every text that the engine lays out, in the order they were added, after the one of the engine for Thai. Text that is laid out already is laid out again once a segmenter is added or leaves. The C++ layer calls it through `text::LanguageSegmentersClient` and implements it through `text::LanguageSegmentersProvider`.

In Lua: the module `haylen.text` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `add(segmenter: object<LanguageSegmenter>, owner: owner)` | `handle<LanguageSegmenter>` | `frame` | `stale` | Adds a segmenter until its owner ends or it is removed. |
| `remove(segmenter: handle<LanguageSegmenter>)` | Nothing | `frame` | `stale` | Removes a segmenter. |

### `haylen.text.Shapers`

A registry service. The shapers of text, which each run of text asks from the one added last, and which leave to the engine the runs that none of them shapes. Bitmap fonts set one glyph for each letter and ask no shaper. Text that is laid out already is laid out again once a shaper is added or leaves. The C++ layer calls it through `text::ShapersClient` and implements it through `text::ShapersProvider`.

In Lua: A shaper reads the tables of a font file for every run of text, which is the work of native code, and scripts change how text splits through `text.addLanguageSegmenter`.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `add(shaper: object<Shaper>, owner: owner)` | `handle<Shaper>` | `frame` | `stale` | Adds a shaper until its owner ends or it is removed. |
| `remove(shaper: handle<Shaper>)` | Nothing | `frame` | `stale` | Removes a shaper. |

## The context tiled

The Tiled maps of the app, which the built-in plugin `haylen.tiled` provides: the `tiled` asset of `.tmj` maps, which plugins of every language load by their paths and read and change by their handles, their sizes, the cells of their tile layers, the objects of their object layers and their custom properties.

The Lua modules that bind the context through its clients, whose names follow the verbs of the Lua API: `haylen.tiled`.

### `haylen.tiled.Maps2D`

A singleton service. The maps that plugins hold, each one an asset of the type `tiled` that the cache shares with every other load of its file and that stays loaded until it is released or its owner ends. The C++ layer calls it through `tiled::Maps2DClient` and implements it through `tiled::Maps2DProvider`.

In Lua: the module `haylen.tiled` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `load(path: string, owner: owner)` | `handle<Map2D>` | `frame` | `notFound`, `failed` | Loads the map of a `.tmj` file of the package and its images without waiting, or takes it from the cache, and holds it until it is released or the owner ends. A map that downloads only when the app asks for it fails with `notFound` until a load in the background brought it. |
| `release(map: handle<Map2D>)` | Nothing | `frame` | `stale` | Lets go of a map, which leaves the cache once nothing else holds it. |
| `getInfo(map: handle<Map2D>)` | `struct<Info>` | `frame` | `stale` | Returns the size of a map. |
| `getTile(map: handle<Map2D>, layer: string, column: i32, row: i32)` | `u32` | `frame` | `notFound`, `stale` | Returns the global id of the tile of a cell of a tile layer with its flip flags, or 0 for an empty cell. |
| `setTile(map: handle<Map2D>, layer: string, column: i32, row: i32, gid: u32)` | Nothing | `frame` | `invalid`, `notFound`, `stale` | Puts a tile into a cell of a tile layer, or empties the cell with 0, which every view of the map draws from its next frame. |
| `getObjects(map: handle<Map2D>, layer: string, objects: sink<Object>)` | Nothing | `frame` | `notFound`, `stale` | Writes the objects of an object layer, or of every object layer, in the order of the map. |
| `getProperty(map: handle<Map2D>, name: string)` | `variant` | `frame` | `stale` | Returns the value of a custom property of a map, or null for a property that the map does not have. |
| `cellToWorld(map: handle<Map2D>, column: i32, row: i32)` | `vec2` | `frame` | `stale` | Returns the position of a cell in pixels of the world: its top left corner, or the top corner of its diamond on an isometric map. |
| `worldToCell(map: handle<Map2D>, position: vec2)` | `struct<Cell>` | `frame` | `stale` | Returns the cell under a position in pixels of the world, in the orientation of the map. |

#### The struct `Maps2D.Info` of tiled

The size of a map.

| Field | Type | Description |
| --- | --- | --- |
| `columns` | `i32` | The columns of the map, or of the chunks that an infinite map holds now. |
| `rows` | `i32` | The rows of the map, or of the chunks that an infinite map holds now. |
| `tileSize` | `vec2` | The size of a cell in pixels of the map. |
| `infinite` | `bool` | Whether the tile layers of the map grow in chunks without a fixed size. |
| `revision` | `u64` | The count of the changes of the map, which grows with every change of a cell or a layer, so a plugin that draws the map knows when to draw it again. |

#### The struct `Maps2D.Cell` of tiled

A cell of the grid of a map.

| Field | Type | Description |
| --- | --- | --- |
| `column` | `i32` | The column of the cell. |
| `row` | `i32` | The row of the cell. |

#### The struct `Maps2D.Object` of tiled

An object of an object layer, with its template merged in.

| Field | Type | Description |
| --- | --- | --- |
| `id` | `u32` | The id of the object, unique in its map. |
| `name` | `string` | The name of the object, which is empty for an object without one. |
| `type` | `string` | The class of the object, which is empty for an object without one. |
| `position` | `vec2` | The origin of the object in pixels of the world, with the offsets of its layer and its groups. |
| `size` | `vec2` | The size of the object in pixels of the map. |
| `rotation` | `f32` | The rotation of the object in radians, clockwise around its origin. |
| `gid` | `u32` | The global id of the tile of a tile object with its flip flags, or 0 for an object of another shape. |
| `visible` | `bool` | Whether the object shows. |
| `properties` | `variant` | A map of the values of the custom properties of the object by their names. |

## The context timers

The timers of the engine, which the built-in plugin `haylen.timers` provides: callbacks that run on the frame thread once a delay passed or at every interval, on scaled or real time, by the process mode that decides how each one behaves while the game is paused.

### `haylen.timers.Timers`

A singleton service. The timers of one engine, which fire in the stage `haylen.stage.update` before the plugins and the scenes update. The C++ layer calls it through `timers::TimersClient` and implements it through `timers::TimersProvider`.

In Lua: the module `haylen.timer` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `after(seconds: f32, fired: callback<Fired>, options: struct<Options>)` | `handle<Timer>` | `frame` | `invalid`, `stale`, `unsupported` | Starts a timer that fires once after the seconds, or in the next update for seconds of 0 or less. The callback is released on the frame thread once the timer ended. |
| `every(seconds: f32, fired: callback<Fired>, options: struct<Options>)` | `handle<Timer>` | `frame` | `invalid`, `stale`, `unsupported` | Starts a timer that fires at every interval, as many times as the count of its options says. A timer fires at most a bounded number of times in one update and drops the intervals it still owes after that. |
| `cancel(timer: handle<Timer>)` | Nothing | `frame` | `stale` | Cancels a timer, which then never fires again. |
| `pause(timer: handle<Timer>)` | Nothing | `frame` | `stale` | Pauses a timer where it is. |
| `resume(timer: handle<Timer>)` | Nothing | `frame` | `stale` | Lets a paused timer run again from where it stood. |
| `isActive(timer: handle<Timer>)` | `bool` | `frame` | None | Tells whether a timer can still fire, which it cannot once it was cancelled, its owner ended or it fired for the last time. |
| `isPaused(timer: handle<Timer>)` | `bool` | `frame` | None | Tells whether a timer is paused by `pause`, which a timer that ended never is. |
| `getCount()` | `u32` | `frame` | None | Counts the timers that have not ended, which the statistics of the engine show. |

#### The struct `Timers.Fired` of timers

What the callback of a timer receives each time it fires.

| Field | Type | Description |
| --- | --- | --- |
| `timer` | `handle<Timer>` | The handle of the timer. |

#### The struct `Timers.Options` of timers

How a timer runs.

| Field | Type | Description |
| --- | --- | --- |
| `processMode` | `enum<core.ProcessMode>` | How the timer behaves while the game is paused, where `inherit` follows the `parent`, or counts as `pausable` without one. |
| `parent` | `object<core.ProcessModeSource>` | The mode that a timer of the mode `inherit` follows, such as the mode of the scene that owns it, which the timer releases once it ended, also when the call fails, or null for none. |
| `unscaled` | `bool` | Whether the timer counts real time, ignoring the time scale. |
| `count` | `i32` | How many times a repeating timer fires, or -1 to fire until it is cancelled. A timer that fires once ignores it. |
| `owner` | `owner` | The owner whose end cancels the timer before it would fire again, or 0. |

## The context tweens

The tweens of the engine, which the built-in plugin `haylen.tweens` provides: animations of the properties that types of the type registry mark with `animate`, on scaled or real time and by the process mode that decides how each one behaves while the game is paused, with the easing curves that plugins add by name.

#### The enum `LoopMode` of tweens

How a tween plays its repeats.

| Value | Description |
| --- | --- |
| `restart` | Plays every loop from the start. |
| `yoyo` | Plays every other loop backwards. |
| `incremental` | Continues every loop from where the previous one ended. |

### `haylen.tweens.Tween`

An interface. A tween that its maker built whole and that a service of tweens plays, such as a tween of scripts with its tracks, its timeline and its callbacks. The service decides when it advances by its time source, its process mode, the time scale of its tag and the reduced motion of the system. The C++ layer calls it through `tweens::TweenClient` and implements it through `tweens::TweenProvider`.

In Lua: Scripts make their tweens with `haylen.tween`, which hands them to the service, so no script implements one.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `getTag()` | `string` | `frame` | None | Returns the tag of the tween, or an empty text for none. |
| `getProcessMode()` | `enum<core.ProcessMode>` | `frame` | None | Returns the mode that the tween follows now, where `inherit` counts as `pausable`. |
| `getTimeSource()` | `enum<TimeSource>` | `frame` | None | Returns the clock that advances the tween. |
| `getMotionReduction()` | `enum<core.MotionReduction>` | `frame` | None | Returns what the tween does while the system asks for reduced motion. |
| `isPlaying()` | `bool` | `frame` | None | Tells whether the tween plays, which it does not while it is paused or once it ended. |
| `isAlive()` | `bool` | `frame` | None | Tells whether the tween has not ended, or has ended and stays to play again. |
| `isOwnerEnded()` | `bool` | `frame` | None | Tells whether the owner of the tween ended, which cancels the tween before it advances again. |
| `advance(seconds: f32)` | Nothing | `frame` | `failed` | Advances the tween by the seconds, which the service scaled already. A callback of the tween that fails fails the call. |
| `complete(withCallbacks: bool)` | Nothing | `frame` | `failed` | Moves the tween to its end at once. A callback of the tween that fails as it hears the end fails the call. |
| `cancel()` | Nothing | `frame` | `failed` | Cancels the tween where it is. A callback of the tween that fails as it hears the end fails the call. |
| `pause()` | Nothing | `frame` | None | Pauses the tween where it is. |
| `resume()` | Nothing | `frame` | None | Lets the paused tween run again from where it stood. |
| `release()` | Nothing | `frame` | None | Lets go of the tween, which its service calls once the tween ended. |

#### The enum `Tween.TimeSource` of tweens

The clock that advances a tween.

| Value | Description |
| --- | --- |
| `scaled` | The time of the frame, which the time scale of the engine scales. |
| `unscaled` | The real time of the frame. |
| `fixedStep` | The fixed step of the app, in the stage `haylen.stage.fixedUpdate`. |

### `haylen.tweens.Easing`

An interface. An easing curve that a plugin adds by name, which maps the progress of a tween from 0 to 1 onto eased progress. The C++ layer calls it through `tweens::EasingClient` and implements it through `tweens::EasingProvider`.

In Lua: the module `haylen.tween` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `apply(progress: f32)` | `f32` | `frame` | None | Eases the progress. |

### `haylen.tweens.Interpolator`

An interface. A blend of the start and the end of a value that a plugin adds by name, such as colors in a color space of its own or a value of a type of the plugin, which a tween names in `interpolator` in place of the blend of the kind of the value. The C++ layer calls it through `tweens::InterpolatorClient` and implements it through `tweens::InterpolatorProvider`.

In Lua: the module `haylen.tween` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `interpolate(from: variant, to: variant, progress: f32)` | `variant` | `frame` | `invalid` | Blends the start and the end of the value at the eased progress. |

### `haylen.tweens.Motion`

An interface. A shape that one value of a tween follows from its start to its end instead of a straight line, such as a wobble or a path of the plugin, which its factory makes for each value that a tween animates. The tween releases it once it ends. The C++ layer calls it through `tweens::MotionClient` and implements it through `tweens::MotionProvider`.

In Lua: the module `haylen.tween` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `evaluate(from: variant, to: variant, progress: f32)` | `variant` | `frame` | `invalid` | Computes the value at the eased progress. |
| `getDistance(from: variant, to: variant)` | `f32` | `frame` | `invalid` | Measures how far the value travels, which a tween that moves at a speed divides by its speed. |
| `release()` | Nothing | `frame` | None | Lets go of the motion. |

### `haylen.tweens.MotionFactory`

An interface. Makes the motions of one kind that a plugin adds by name, which a tween names in `motion` with the parameters of `motionParameters`. The C++ layer calls it through `tweens::MotionFactoryClient` and implements it through `tweens::MotionFactoryProvider`.

In Lua: the module `haylen.tween` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `make(parameters: variant)` | `object<Motion>` | `frame` | `invalid` | Makes the motion of one value of a tween. |

### `haylen.tweens.TweenTrack`

An interface. The values that a tween writes on one target of a plugin, such as the fields of an object of its own, which `animateTrack` of `haylen.tweens.Tweens` plays with the timing, the easing and the callbacks of a tween. The service releases it once the tween ended. The C++ layer calls it through `tweens::TweenTrackClient` and implements it through `tweens::TweenTrackProvider`.

In Lua: Scripts animate the fields of their tables and objects with `haylen.tween`, which writes them itself, so no script implements a track.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `begin()` | Nothing | `frame` | `failed` | Reads the start and the end of every value from the target, once, when the tween first renders. |
| `render(progress: f32, loops: i32)` | Nothing | `frame` | `failed` | Writes the values at the eased progress. |
| `isAlive()` | `bool` | `frame` | None | Whether the target still takes values, which cancels the tween before it writes again once it answers false. |
| `getDistance()` | `f32` | `frame` | None | The longest distance that a value of the track travels, which a tween that moves at a speed divides by its speed. |
| `release()` | Nothing | `frame` | None | Lets go of the track. |

### `haylen.tweens.Tweens`

A singleton service. The tweens of one engine, which advance in the stage `haylen.stage.update`, or in `haylen.stage.fixedUpdate` for tweens that take fixed steps, before the plugins and the scenes. Tweens with a tag share the time scale of their tag. The C++ layer calls it through `tweens::TweensClient` and implements it through `tweens::TweensProvider`.

In Lua: the module `haylen.tween` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `animate(object: instance, property: string, finished: callback<Finished>, options: struct<Options>)` | `handle<Tween>` | `frame` | `invalid`, `stale`, `unsupported` | Plays a tween of a property of an object from the value of `from` to the value of `to`. The callback is released on the frame thread once the tween ended. |
| `animateTrack(track: object<TweenTrack>, finished: callback<Finished>, options: struct<Options>)` | `handle<Tween>` | `frame` | `invalid`, `stale`, `unsupported` | Plays a tween that writes its values through a track of the caller, with the timing, the easing and the callbacks of the options, whose `from`, `to`, `interpolator` and `motion` the track replaces and stay empty. The track and the callback are released on the frame thread once the tween ended. |
| `cancel(tween: handle<Tween>)` | Nothing | `frame` | `stale`, `failed` | Cancels a tween where it is, and its callback hears that it did not complete. A callback that fails as it hears the end fails the call. |
| `complete(tween: handle<Tween>)` | Nothing | `frame` | `stale`, `failed` | Moves a tween to its end at once, and its callback hears that it completed. A callback that fails as it hears the end fails the call. |
| `pause(tween: handle<Tween>)` | Nothing | `frame` | `stale` | Pauses a tween where it is. |
| `resume(tween: handle<Tween>)` | Nothing | `frame` | `stale` | Lets a paused tween run again from where it stood. |
| `cancelTag(tag: string)` | Nothing | `frame` | `failed` | Cancels every tween with the tag. A callback of a tween that fails as it hears the end fails the call. |
| `play(tween: object<Tween>)` | `handle<Tween>` | `frame` | `invalid`, `unsupported` | Plays a tween that its maker built whole, such as a tween of scripts with its tracks, its timeline and its callbacks. The tween starts in the next update. |
| `overwrite(tween: handle<Tween>)` | Nothing | `frame` | `stale`, `unsupported`, `failed` | Makes a tween the only one that animates its fields, so every other tween gives up the same fields of the same targets and a tween left with nothing to animate is cancelled. |
| `completeTag(tag: string, options: struct<Completion>)` | Nothing | `frame` | `failed`, `unsupported` | Moves every tween with the tag to its end at once. A callback of a tween that fails as it hears the end fails the call. |
| `pauseTag(tag: string)` | Nothing | `frame` | `failed` | Pauses every tween with the tag where it is. |
| `resumeTag(tag: string)` | Nothing | `frame` | `failed` | Lets every paused tween with the tag run again from where it stood. |
| `cancelAll()` | Nothing | `frame` | `failed` | Cancels every tween. A callback of a tween that fails as it hears the end fails the call. |
| `setTimeScale(tag: string, scale: f32)` | Nothing | `frame` | `invalid` | Scales the time of every tween with the tag, including tweens that take the tag later. |
| `getTimeScale(tag: string)` | `f32` | `frame` | None | Returns the time scale of a tag, which is 1 for a tag that no one scaled. |
| `getCount()` | `u32` | `frame` | None | Counts the tweens that play or wait to play, which the statistics of the engine show. |

#### The struct `Tweens.Completion` of tweens

How tweens move to their end at once.

| Field | Type | Description |
| --- | --- | --- |
| `withCallbacks` | `bool` | Whether the callbacks of the tweens hear the end. |

#### The struct `Tweens.Finished` of tweens

What the callback of a tween receives once the tween ends.

| Field | Type | Description |
| --- | --- | --- |
| `tween` | `handle<Tween>` | The handle of the tween. |
| `completed` | `bool` | Whether the tween reached its end, which is false for a tween that was cancelled or whose object or owner ended first. |

#### The struct `Tweens.Options` of tweens

How a tween plays.

| Field | Type | Description |
| --- | --- | --- |
| `from` | `variant` | The value the tween starts at, or nil to start at the value the property has when the tween starts. |
| `to` | `variant` | The value the tween ends at, or nil to end at the value the property has when the tween is made. One of `from` and `to` must hold a value of the kind of the property. |
| `duration` | `f32` | The seconds of one loop, which must be finite and not negative. |
| `delay` | `f32` | The seconds before the tween starts, which must be finite and not negative. |
| `ease` | `string` | The name of a standard easing curve, such as `quadOut`, or of a curve of the registry `Easings`, or an empty text for `linear`. |
| `interpolator` | `string` | The name of an interpolator of the registry `Interpolators`, or an empty text for the blend of the kind of the value. |
| `motion` | `string` | The name of a motion of the registry `Motions`, or an empty text for a straight line from the start to the end. |
| `motionParameters` | `variant` | The parameters that the motion is made with. |
| `repeatCount` | `i32` | How many times the tween repeats after its first loop, or -1 to repeat until it is cancelled. |
| `loopMode` | `enum<LoopMode>` | How the tween plays its repeats. |
| `processMode` | `enum<core.ProcessMode>` | How the tween behaves while the game is paused, where `inherit` counts as `pausable`. |
| `parent` | `object<core.ProcessModeSource>` | The mode that a tween of the mode `inherit` follows, such as the mode of the scene that owns it, which the tween releases once it ended, also when the call fails, or null for none. |
| `unscaled` | `bool` | Whether the tween plays in real time, ignoring the time scale. |
| `tag` | `string` | The tag that groups the tween with others for `cancelTag` and `setTimeScale`, or an empty text. |
| `target` | `owner` | The owner of the object, whose end cancels the tween before it writes into the object again. A value other than 0 is required. |
| `owner` | `owner` | The owner whose end cancels the tween, or 0. |

### `haylen.tweens.Easings`

A registry service. The easing curves that plugins add by name, which tweens and the transitions of scenes take next to the standard curves. The C++ layer calls it through `tweens::EasingsClient` and implements it through `tweens::EasingsProvider`.

In Lua: the module `haylen.tween` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `add(name: string, easing: object<Easing>, owner: owner)` | `handle<Easing>` | `frame` | `invalid`, `stale` | Adds an easing curve under an owner, whose end removes it. The name must differ from the standard curves and from every other curve. |
| `remove(easing: handle<Easing>)` | Nothing | `frame` | `stale` | Removes an easing curve. The tweens that ease with it keep easing with it until they end. |

### `haylen.tweens.Interpolators`

A registry service. The interpolators that plugins add by name, which a tween names in `interpolator` in place of the blend of the kind of its value. The C++ layer calls it through `tweens::InterpolatorsClient` and implements it through `tweens::InterpolatorsProvider`.

In Lua: the module `haylen.tween` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `add(name: string, interpolator: object<Interpolator>, owner: owner)` | `handle<Interpolator>` | `frame` | `invalid`, `stale` | Adds an interpolator under an owner, whose end removes it. The name must differ from every other interpolator. |
| `remove(interpolator: handle<Interpolator>)` | Nothing | `frame` | `stale` | Removes an interpolator. The tweens that blend with it keep blending with it until they end. |

### `haylen.tweens.Motions`

A registry service. The motions that plugins add by name, which a tween names in `motion` with its parameters, next to the motions of the engine, such as jumps, paths and shakes. The C++ layer calls it through `tweens::MotionsClient` and implements it through `tweens::MotionsProvider`.

In Lua: the module `haylen.tween` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `add(name: string, factory: object<MotionFactory>, owner: owner)` | `handle<MotionFactory>` | `frame` | `invalid`, `stale` | Adds the factory of a motion under an owner, whose end removes it. The name must differ from every other motion. |
| `remove(factory: handle<MotionFactory>)` | Nothing | `frame` | `stale` | Removes a motion. The tweens that follow it keep following it until they end. |

## The context ui

The interface of the engine, which the built-in plugin `haylen.ui` provides: the GUIs that the app mounts from trees of nodes, the themes that draw them and the navigation between the screens of the app.

#### The enum `Placement` of ui

Where a GUI lays out its root: inside the safe area, over the whole visible screen, or inside the area of a node of another GUI, such as the middle between the bars of an app.

| Value | Description |
| --- | --- |
| `safe` | Inside the safe area of the screen. |
| `screen` | Over the whole visible screen. |
| `region` | Inside the area of a node of another GUI, such as the middle between the bars of an app, where only the navigation mounts the GUI of a screen. |

#### The enum `NodeState` of ui

A state of a node that picks the styles of its parts, which a kind of a plugin reports as the bit `1 << value`.

| Value | Description |
| --- | --- |
| `hovered` | A mouse or a pen is over the node. |
| `pressed` | A pointer, a key or a button presses the node. |
| `focused` | The node holds the focus. |
| `focusVisible` | The node holds the focus and its ring shows. |
| `focusWithin` | A node inside the node holds the focus. |
| `selected` | The node is selected. |
| `checked` | The node is checked or on. |
| `indeterminate` | The node is partly checked. |
| `expanded` | The node is open, such as a menu that shows its items. |
| `disabled` | The node takes no input. |
| `readOnly` | The value of the node shows without changing. |
| `invalid` | The value of the node is not valid. |
| `editing` | The node edits its value. |
| `empty` | The node holds no value. |
| `dragging` | The node moves with a drag. |
| `dropTarget` | A drag holds a payload over the node that the node takes. |
| `loading` | The node waits for what it shows. |

### `haylen.ui.Painter`

An interface. What a kind of node or a layer of a plugin draws with, in units of the UI, which the UI hands it for the duration of the call that paints. The UI records what it draws and replays it in the place of the node or the layer, inside the clips of the areas that scroll around it. The C++ layer calls it through `ui::PainterClient` and implements it through `ui::PainterProvider`.

In Lua: the module `haylen.plugins` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `fillRect(bounds: rect, radius: f32, color: color)` | Nothing | `frame` | None | Fills a rectangle whose corners round by a radius. |
| `strokeRect(bounds: rect, radius: f32, width: f32, color: color)` | Nothing | `frame` | None | Draws the outline of a rectangle whose corners round by a radius, inside its edge. |
| `fillCircle(center: vec2, radius: f32, color: color)` | Nothing | `frame` | None | Fills a circle. |
| `drawLine(from: vec2, to: vec2, width: f32, color: color)` | Nothing | `frame` | None | Draws a straight line. |
| `drawText(bounds: rect, text: string, color: color)` | Nothing | `frame` | `failed` | Draws a line of text in the body font of the theme, from the left of the bounds and centered between their top and bottom, cut with an ellipsis where it is wider than them. |
| `drawImage(path: string, bounds: rect, tint: color)` | Nothing | `frame` | `failed` | Draws an image of the package of the app stretched over a rectangle, which the UI loads in the background and draws once it arrived. |
| `pushClip(bounds: rect, radius: f32)` | Nothing | `frame` | None | Clips what the painter draws after the call to a rectangle whose corners round by a radius, inside the clip before it, until `popClip`. |
| `popClip()` | Nothing | `frame` | `invalid` | Ends the clip that the last `pushClip` began. |
| `drawBox(part: string, bounds: rect)` | Nothing | `frame` | `invalid` | Draws the box of the node or of a part of its kind as the style of the node resolves it in its states: its background, border, corners and shadows. Only the painter of a kind of node has a style, so the painter of a layer fails. |
| `getTextColor(part: string)` | `color` | `frame` | `invalid` | Returns the text color of the node or of a part of its kind, as the style of the node resolves it in its states, or the text color of the theme when the style sets none. Only the painter of a kind of node has a style, so the painter of a layer fails. |
| `getStyleColor(part: string, property: string)` | `color` | `frame` | `invalid` | Returns the value of a style property of the kind that holds a color, for the node or one of its parts, as the style of the node resolves it in its states. A change of the value paints the node again. Only the painter of a kind of node has a style, so the painter of a layer fails, as does a property that the kind does not declare or that holds a number. |
| `getStyleNumber(part: string, property: string)` | `f32` | `frame` | `invalid` | Returns the value of a style property of the kind that holds a number, for the node or one of its parts, as the style of the node resolves it in its states. A change of the value paints the node again. Only the painter of a kind of node has a style, so the painter of a layer fails, as does a property that the kind does not declare or that holds a color. |

### `haylen.ui.ComponentKind`

An interface. A kind of node that a plugin adds to the UI, such as a gauge, a waveform or a container that lays its children out in a way of its own, whose nodes lay out and paint with the nodes of the built-in kinds. Each node holds an object of the registered type of the kind, which the kind makes and destroys, and whose properties the trees of the GUIs set through the accessors of the type. The object of the kind stays usable until it destroyed the last node it made. The C++ layer calls it through `ui::ComponentKindClient` and implements it through `ui::ComponentKindProvider`.

In Lua: the module `haylen.ui` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `create(options: struct<Node>)` | `instance` | `frame` | `failed`, `unsupported` | Makes the object of a new node. |
| `destroy(node: instance)` | Nothing | `frame` | None | Destroys the object of a node that left its GUI. |
| `measure(node: instance, available: vec2, children: object<ComponentChildren>)` | `vec2` | `frame` | `failed` | Returns the size that the content of the node takes within the room that the layout offers, measuring the children that it lays out through `children`. |
| `arrange(node: instance, bounds: rect, children: object<ComponentChildren>)` | Nothing | `frame` | `failed` | Hears where the content of the node lies once the layout placed it, and places each of its children inside it through `children`. A child that the kind does not place lies over the whole content. |
| `paint(node: instance, painter: object<Painter>, bounds: rect)` | Nothing | `frame` | `failed` | Paints the content of the node under its children, which the UI records again only after a property of the node changed, its states changed or its layout moved it. |

#### The struct `ComponentKind.Node` of ui

What the UI tells of a node that a kind makes.

| Field | Type | Description |
| --- | --- | --- |
| `kind` | `string` | The name of the kind of the node, which tells the kinds apart when one object of a plugin serves several. |

### `haylen.ui.ComponentChildren`

An interface. The children of a node of a kind of a plugin, which the UI hands the kind while it measures and arranges the node, in the order of the tree. The C++ layer calls it through `ui::ComponentChildrenClient` and implements it through `ui::ComponentChildrenProvider`.

In Lua: the module `haylen.ui` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `getCount()` | `u32` | `frame` | None | Returns how many children the node has. |
| `measure(index: u32, available: vec2)` | `vec2` | `frame` | `invalid`, `failed` | Measures a child within a room, which lays out its own children. |
| `place(index: u32, bounds: rect)` | Nothing | `frame` | `invalid`, `failed` | Places a child once the node knows where its content lies, which arranges the children of the child. |

### `haylen.ui.ComponentControl`

An interface. What makes the nodes of a kind of a plugin a control: the pointers, keys and navigation actions that reach them, the states that pick the styles of their parts and what screen readers read of them. The focus reaches a node of a kind whose description makes it focusable, the screen readers act on it through the focus as a keyboard does, and a press, a hover and the focus set their states by themselves. The C++ layer calls it through `ui::ComponentControlClient` and implements it through `ui::ComponentControlProvider`.

In Lua: the module `haylen.ui` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `handlePointer(node: instance, event: struct<Layer.Pointer>)` | Nothing | `frame` | `failed`, `unsupported` | Hears a pointer that the node won, from its press to its release, and the mouse or a pen that enters and leaves it. A node of a control wins the tap of a pointer that goes down on it, while an area that scrolls around it takes a pointer that travels past the slop. |
| `handleKey(node: instance, event: struct<Layer.Key>)` | `bool` | `frame` | `failed`, `unsupported` | Hears a key while the focus is on the node or on a node inside it, which goes on to the node around it unless the node takes it. |
| `handleAction(node: instance, event: struct<Layer.Action>)` | `bool` | `frame` | `failed`, `unsupported` | Hears a navigation action while the focus is on the node or on a node inside it, such as `accept` from a key, a gamepad, a remote or a screen reader that activates the node. |
| `getStates(node: instance)` | `u32` | `frame` | `failed` | Returns the states of the node that the kind decides, such as `checked` or `loading`, which the UI reads as it draws the node and which pick the styles of its parts with the states that the UI sets. |
| `describe(node: instance, elements: object<AccessibilityElements>)` | `bool` | `frame` | `invalid`, `unsupported`, `failed` | Describes the node to screen readers with one element, whose role, label, value, hint, states and actions the node takes, while the UI gives it its id, its parent and its bounds. |

### `haylen.ui.Screen`

An interface. A screen of a plugin that the navigation shows in a stack, a tab, a split or a presentation. The navigation builds its GUI from the tree that the screen returns the first time it shows, keeps that GUI while the screen lives and tells the screen each step of its life, after which `remove` ends it and the navigation calls it no more. The C++ layer calls it through `ui::ScreenClient` and implements it through `ui::ScreenProvider`.

In Lua: the module `haylen.plugins` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `build()` | `variant` | `frame` | `failed` | Returns the tree of nodes of the GUI of the screen, which the navigation builds the first time the screen shows. The tree is a map with the `kind` of its root, its properties and its `children`, as the GUI files of the UI hold it. |
| `appear()` | Nothing | `frame` | None | The screen starts to show, as it comes on top of its stack, its presentation opens or its tab shows again. |
| `appeared()` | Nothing | `frame` | None | The transition that showed the screen ended, and input reaches it. |
| `disappear()` | Nothing | `frame` | None | The screen starts to leave the screen. |
| `disappeared()` | Nothing | `frame` | None | The screen no longer shows. |
| `update(deltaSeconds: f32)` | Nothing | `frame` | None | Runs every frame in which the screen draws, on real time. |
| `back()` | `bool` | `frame` | None | Hears that the system back is about to take the screen away, such as to ask first whether to drop a draft. |
| `remove()` | Nothing | `frame` | None | The screen left its stack or its presentation for good, and its GUI unmounts right after. |

### `haylen.ui.NavigationEffect`

An interface. How a screen of the navigation looks at a point of its transition, which `haylen.ui.NavigationEffects` keeps by name, such as an effect that flips the screens like cards. The navigation asks it in every frame of a transition for each screen that comes or goes, and draws the screen, with the surface of its presentation, moved by the offset of the pose and scaled around its center, faded and tinted by the rest of it. The C++ layer calls it through `ui::NavigationEffectClient` and implements it through `ui::NavigationEffectProvider`.

In Lua: the module `haylen.ui` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `pose(frame: struct<Frame>)` | `struct<Pose>` | `frame` | `failed`, `unsupported` | Returns how the screen draws at a point of its transition. |

#### The struct `NavigationEffect.Frame` of ui

Where a screen stands in its transition.

| Field | Type | Description |
| --- | --- | --- |
| `distance` | `f32` | The distance of the screen from its place, 0 where it rests and 1 out of sight. |
| `across` | `vec2` | The offset that takes the screen out of its area across the reading direction toward the side it comes from or goes to, mirrored in a right to left interface, in units of the UI. |
| `below` | `f32` | The distance down that takes the screen below the screen of the device, in units of the UI. |
| `above` | `bool` | Whether the screen is the one above the other, the one that comes or the one that goes back, which a presentation always is. |
| `reducedMotion` | `bool` | Whether the system asks for reduced motion, which an effect that moves the screen answers with a cross fade. |

#### The struct `NavigationEffect.Pose` of ui

How the screen draws. Every field counts, so the pose of a screen where it rests has no offset, a scale of 1 on both axes, an opacity of 1 and a white tint.

| Field | Type | Description |
| --- | --- | --- |
| `offset` | `vec2` | How far the screen moves from its place, in units of the UI. |
| `scale` | `vec2` | The scale of the screen around its center. |
| `opacity` | `f32` | The opacity of the screen, from 0 to 1. |
| `tint` | `color` | The color that multiplies the colors of the screen. |

### `haylen.ui.PresentationStyle`

An interface. How the presentations of a style lay out, look and move, which `haylen.ui.PresentationStyles` keeps by name, such as a panel that slides in from the end edge. The navigation reads the traits of the style once as it presents a screen, and in every frame that the presentation draws asks whether the style becomes another one on that frame, then asks the layout of the style it shows as. The C++ layer calls it through `ui::PresentationStyleClient` and implements it through `ui::PresentationStyleProvider`.

In Lua: the module `haylen.ui` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `describe()` | `struct<Traits>` | `frame` | `failed` | Returns the traits of the style. |
| `adapt(frame: struct<Frame>)` | `string` | `frame` | `failed`, `unsupported` | Returns the name of the style that a presentation takes on a frame instead of this one, such as `sheet` on a compact screen, or an empty name to keep this style. The navigation follows one change of style. |
| `layout(frame: struct<Frame>)` | `struct<Layout>` | `frame` | `failed`, `unsupported` | Returns where a presentation lays out its screen and how it looks on a frame. |

#### The enum `PresentationStyle.Drag` of ui

How the person drags the surface toward where it closes.

| Value | Description |
| --- | --- |
| `none` | Not at all. |
| `down` | Down, and it closes once the drag takes it a third of its height or flings it. |
| `start` | Toward the start edge, and it closes once the drag takes it a third of its width or flings it. |
| `detents` | Between the detents of the presentation, and it closes below the lowest one. |

#### The struct `PresentationStyle.Traits` of ui

What every presentation of the style takes as it is presented.

| Field | Type | Description |
| --- | --- | --- |
| `effect` | `string` | The effect of the transition of a presentation that names none, or empty for `rise`. |
| `duration` | `f32` | The duration of that transition in seconds, or 0 for the duration of the engine. |
| `modeless` | `bool` | Whether a presentation of the style may leave the input and the focus of the app under it. |
| `anchored` | `bool` | Whether a presentation of the style needs the node it points at as its anchor. |

#### The struct `PresentationStyle.Frame` of ui

What the layout of a presentation depends on, with the options of the presentation.

| Field | Type | Description |
| --- | --- | --- |
| `display` | `rect` | The visible area of the screen in UI coordinates. |
| `safe` | `rect` | The safe area of the screen in UI coordinates. |
| `pointsPerUnit` | `f32` | The points of the screen that one UI unit spans. |
| `radius` | `f32` | The corner radius of the panels of the theme, in UI units. |
| `contentHeight` | `f32` | The height that the screen measures at the width of its area, in UI units. |
| `anchored` | `bool` | Whether the node that the presentation points at drew in this frame or the last one. |
| `anchor` | `rect` | Where the node that the presentation points at drew, while `anchored` is set. |
| `rightToLeft` | `bool` | Whether the UI reads from right to left. |
| `compact` | `bool` | Whether the screen is compact, narrower than a form sheet with its margins or too short to float a card in. |
| `offset` | `f32` | How far a drag or a glide moved the surface from where it rests toward where it closes, in UI units. |
| `top` | `f32` | The top of the surface at the detent the presentation rests at, moved by `offset` and stretched past the highest detent, in UI units. |
| `highest` | `f32` | The top of the surface at the highest detent of the presentation. |
| `lowest` | `f32` | The top of the surface at the lowest detent of the presentation. |
| `modal` | `bool` | Whether the presentation takes the input and the focus of everything under it. |
| `width` | `f32` | The width that the presentation asks for in UI units, or 0 when it asks for none. |
| `maxWidth` | `f32` | The widest that the presentation grows, in UI units. |
| `maxHeight` | `f32` | The tallest that the presentation grows, in UI units. |
| `grabber` | `bool` | Whether the presentation shows the grabber of a sheet. |

#### The struct `PresentationStyle.Layout` of ui

Where a presentation lays out its screen and how it looks.

| Field | Type | Description |
| --- | --- | --- |
| `area` | `rect` | Where the screen lays out, in UI coordinates. |
| `surface` | `rect` | Where the surface draws, or an empty rectangle for none, as a dialog that draws its own card. |
| `radii` | `vec4` | The radius of each corner of the surface, from the top left clockwise. |
| `grabber` | `rect` | Where the grabber draws, or an empty rectangle for none. |
| `arrow` | `bool` | Whether an arrow points from the surface at the anchor. |
| `arrowTip` | `vec2` | The tip of the arrow, while `arrow` is set. |
| `arrowUp` | `bool` | Whether the arrow points up, from a surface under its anchor. |
| `behindScale` | `f32` | How much the GUIs behind a modal presentation shrink, 1 for not at all. |
| `backdrop` | `bool` | Whether a modal presentation dims what lies under it. |
| `shadow` | `bool` | Whether the surface casts the shadow of the theme. |
| `background` | `bool` | Whether the surface takes the background color of the theme instead of its panel color. |
| `drag` | `enum<Drag>` | How the person drags the surface toward where it closes. |

### `haylen.ui.MessageStyle`

An interface. How the messages of a style behave, which `haylen.ui.MessageStyles` keeps by name, such as a bubble of a chat. The theme paints every style. The service reads the traits of the style once as it adds it, and a message keeps them from the moment it is shown. The C++ layer calls it through `ui::MessageStyleClient` and implements it through `ui::MessageStyleProvider`.

In Lua: the module `haylen.ui` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `describe()` | `struct<Traits>` | `frame` | `failed` | Returns the traits of the style. |

#### The enum `MessageStyle.Position` of ui

Where the messages of the style stack when they name no position, the middle, the start or the end of the top or bottom edge of the safe area.

| Value | Description |
| --- | --- |
| `top` | The middle of the top edge. |
| `topStart` | The start of the top edge. |
| `topEnd` | The end of the top edge. |
| `bottom` | The middle of the bottom edge. |
| `bottomStart` | The start of the bottom edge. |
| `bottomEnd` | The end of the bottom edge. |

#### The enum `MessageStyle.Corners` of ui

The corners that round the messages of the style.

| Value | Description |
| --- | --- |
| `pill` | A pill of the theme metric `toastRadius`, as toasts take. |
| `control` | The corners of the controls of the theme, as snackbars take. |
| `panel` | The corners of the panels of the theme, as banners take. |

#### The enum `MessageStyle.Travel` of ui

How far a message of the style travels as it comes in.

| Value | Description |
| --- | --- |
| `margin` | The margin of its stack, as toasts do. |
| `height` | Its whole height past the edge, as a banner drops in under the status bar. |

#### The struct `MessageStyle.Traits` of ui

How the messages of the style behave.

| Field | Type | Description |
| --- | --- | --- |
| `position` | `enum<Position>` | Where its messages stack when they name no position. |
| `duration` | `f32` | How long a message without an action stays in seconds, where 0 keeps it until something lets it go. |
| `actionDuration` | `f32` | How long a message with an action stays in seconds, where 0 keeps it until something lets it go. |
| `limit` | `u32` | How many messages of the style a list shows at once, or 0 for the theme metric `toastLimit`. |
| `replaces` | `bool` | Whether a message that waits replaces the one of the style and position that shows with a lower priority. |
| `fill` | `bool` | Whether its messages fill the width of their stack instead of fitting their text. |
| `corners` | `enum<Corners>` | The corners that round its messages. |
| `travel` | `enum<Travel>` | How far its messages travel as they come in. |

### `haylen.ui.Layer`

An interface. A layer of a plugin in the layer stack of the UI, which draws above or below the GUIs of the app by its order and hears the input that the layers above it leave, such as the GUI of a tool that a plugin draws itself. The first layer that takes an event ends its way down, and a layer that takes a press keeps every later event of that pointer, key or action until it is released. The C++ layer calls it through `ui::LayerClient` and implements it through `ui::LayerProvider`.

In Lua: the module `haylen.plugins` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `hitTest(point: vec2)` | `bool` | `frame` | None | Returns whether what the layer drew in the last frame covers a point, which is what the person saw. |
| `handlePointer(event: struct<Pointer>)` | `bool` | `frame` | `failed`, `unsupported` | Hears an event of a pointer and returns whether the layer takes it. A layer that lets a press pass sends it on to the layers below. |
| `handleKey(event: struct<Key>)` | `bool` | `frame` | `failed`, `unsupported` | Hears a key and returns whether the layer takes it. |
| `handleAction(event: struct<Action>)` | `bool` | `frame` | `failed`, `unsupported` | Hears an action of the navigation and returns whether the layer takes it. |
| `draw(painter: object<Painter>)` | Nothing | `frame` | `failed` | Draws the layer in its turn, after the layers under it. |
| `isAnimating()` | `bool` | `frame` | None | Returns whether what the layer shows still moves, so an app that redraws on change keeps drawing frames. |

#### The enum `Layer.PointerPhase` of ui

What a pointer did.

| Value | Description |
| --- | --- |
| `down` | It pressed. |
| `move` | It moved, pressed or not. |
| `up` | It released. |
| `cancel` | Its press ended without a release, such as when a layer above took it. |
| `wheel` | A wheel or a trackpad scrolled under it. |
| `enter` | It came over the UI, such as a mouse that entered the window or a pen that came near the screen. |
| `leave` | It left the UI. |

#### The enum `Layer.PointerDevice` of ui

The device of a pointer.

| Value | Description |
| --- | --- |
| `mouse` | A mouse or a trackpad. |
| `touch` | A finger. |
| `pen` | A pen. |

#### The enum `Layer.Modifier` of ui

The bits of the modifier keys held with a key.

| Value | Description |
| --- | --- |
| `shift` | The shift key, the bit 1. |
| `control` | The control key, the bit 2. |
| `alt` | The alt or option key, the bit 4. |
| `super` | The command, Windows or super key, the bit 8. |

#### The enum `Layer.NavigationAction` of ui

The actions that move through the UI and use what has the focus.

| Value | Description |
| --- | --- |
| `accept` | Uses what has the focus. |
| `cancel` | Goes back or closes. |
| `left` | Moves the focus left. |
| `right` | Moves the focus right. |
| `up` | Moves the focus up. |
| `down` | Moves the focus down. |
| `menu` | Opens the menu. |
| `focus` | Moves the focus between the game and the UI. |
| `pagePrevious` | Goes to the previous page or tab. |
| `pageNext` | Goes to the next page or tab. |
| `first` | Goes to the first item. |
| `last` | Goes to the last item. |

#### The struct `Layer.Pointer` of ui

An event of a pointer over the UI.

| Field | Type | Description |
| --- | --- | --- |
| `phase` | `enum<PointerPhase>` | What the pointer did. |
| `id` | `u64` | The pointer, which keeps its id from its press to its release. |
| `device` | `enum<PointerDevice>` | The device of the pointer. |
| `position` | `vec2` | Where the pointer is, in units of the UI. |
| `scroll` | `vec2` | How far a wheel or a trackpad scrolls, in points of the screen, for the phase `wheel`. |

#### The struct `Layer.Key` of ui

A key that went down, repeated or came up.

| Field | Type | Description |
| --- | --- | --- |
| `key` | `string` | The name of the key, such as `enter` or `a`, as `haylen.input` names it. |
| `down` | `bool` | Whether the key went down or repeated, rather than came up. |
| `repeat` | `bool` | Whether the key repeats while it is held. |
| `modifiers` | `u32` | The modifier keys held, the bits of `Modifier`. |
| `cancelled` | `bool` | Whether a press that the layer took ended without its release, such as when the window lost the focus. |

#### The struct `Layer.Action` of ui

An action of the navigation of the UI that a key, a gamepad or a remote pressed or released.

| Field | Type | Description |
| --- | --- | --- |
| `action` | `enum<NavigationAction>` | The action. |
| `down` | `bool` | Whether the action was pressed, rather than released. |
| `cancelled` | `bool` | Whether a press that the layer took ended without its release, such as when the window lost the focus. |

### `haylen.ui.AccessibilityElements`

An interface. Where an accessibility provider adds the elements that screen readers read for what it draws, which the UI hands it for the duration of the call. The C++ layer calls it through `ui::AccessibilityElementsClient` and implements it through `ui::AccessibilityElementsProvider`.

In Lua: the module `haylen.plugins` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `add(element: struct<platform.Accessibility.Element>)` | Nothing | `frame` | `invalid`, `unsupported` | Adds an element, whose id the provider gives and keeps from frame to frame, so the platform follows it. |

### `haylen.ui.AccessibilityProvider`

An interface. What screen readers read for something that a plugin draws without nodes of the UI, such as a layer of its own or a game in a play area, and how it answers their actions. The C++ layer calls it through `ui::AccessibilityProviderClient` and implements it through `ui::AccessibilityProviderProvider`.

In Lua: the module `haylen.plugins` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `describe(elements: object<AccessibilityElements>)` | Nothing | `frame` | `failed` | Adds the elements of this frame, which the UI asks for only while the platform or the app wants the tree and compares with those of the last frame, so the platform hears only what changed. |
| `perform(element: u64, action: enum<platform.Accessibility.Action>)` | `bool` | `frame` | `failed` | Performs an action that a screen reader asked of an element of the provider, and returns whether it did. |

### `haylen.ui.TextInputSession`

An interface. A field of text that a plugin draws itself, such as a field of a layer of its own, which edits through the text input of the platform with its input methods and its on-screen keyboard while its session lasts. The C++ layer calls it through `ui::TextInputSessionClient` and implements it through `ui::TextInputSessionProvider`.

In Lua: the module `haylen.plugins` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `edit(text: string, selectionStart: i32, selectionEnd: i32)` | Nothing | `frame` | `failed` | Hears the text and the selection of the field after the person typed, composed, pasted or moved the caret. |
| `submit()` | Nothing | `frame` | `failed` | Hears that the person pressed the return key of a field of one line. |
| `end()` | Nothing | `frame` | `failed` | Hears that the editing ended without the plugin, such as when the person pressed escape, closed the on-screen keyboard or another field took the text input, after which the session no longer hears the field. |

### `haylen.ui.LanguageProvider`

An interface. A source of the language services of the code editors of a language, such as a client of the Language Server Protocol that a plugin brings: the suggestions that complete the word at the caret, the hint of a word, the signature of a call, the code actions of a selection, the edits that format the text and the diagnostics of the text. The editor asks it only for the services that its capabilities name, each request with an id, the revision of the text and the whole text, and the provider answers each request once through its callback on the frame thread, in the call or in a later frame. The editor cancels a request that a newer one or an edit left behind and drops its answer. The C++ layer calls it through `ui::LanguageProviderClient` and implements it through `ui::LanguageProviderProvider`.

In Lua: the module `haylen.ui` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `suggest(request: struct<Request>, done: callback<SuggestionsAnswer>)` | Nothing | `frame` | `unsupported`, `failed` | Answers with the suggestions that complete the word at the caret. The provider calls the callback once on the frame thread, in the call or in a later frame. |
| `hover(request: struct<Request>, done: callback<HoverAnswer>)` | Nothing | `frame` | `unsupported`, `failed` | Answers with the hint of the place. The provider calls the callback once on the frame thread, in the call or in a later frame. |
| `signature(request: struct<Request>, done: callback<SignatureAnswer>)` | Nothing | `frame` | `unsupported`, `failed` | Answers with the signature of the call around the caret. The provider calls the callback once on the frame thread, in the call or in a later frame. |
| `findActions(request: struct<Request>, done: callback<ActionsAnswer>)` | Nothing | `frame` | `unsupported`, `failed` | Answers with the code actions of the selection. The provider calls the callback once on the frame thread, in the call or in a later frame. |
| `format(request: struct<Request>, done: callback<EditsAnswer>)` | Nothing | `frame` | `unsupported`, `failed` | Answers with the edits that format the text. The provider calls the callback once on the frame thread, in the call or in a later frame. |
| `diagnose(request: struct<Request>, done: callback<DiagnosticsAnswer>)` | Nothing | `frame` | `unsupported`, `failed` | Answers with the diagnostics of the text. The provider calls the callback once on the frame thread, in the call or in a later frame. |
| `cancel(id: u64)` | Nothing | `frame` | `failed` | Hears that the editor no longer wants the answer to a request, so the provider may stop its work, which the editor calls only for a provider whose capabilities say that it cancels. |

#### The enum `LanguageProvider.Service` of ui

A service that a provider may offer.

| Value | Description |
| --- | --- |
| `suggestions` | The suggestions that complete the word at the caret. |
| `hover` | The hint of the word under a resting pointer. |
| `signature` | The signature of the call around the caret. |
| `actions` | The code actions of the selection. |
| `formatting` | The edits that format the text. |
| `diagnostics` | The diagnostics of the text. |

#### The enum `LanguageProvider.SuggestionKind` of ui

What a suggestion stands for, which sets the mark beside it in the list.

| Value | Description |
| --- | --- |
| `text` | Plain text. |
| `keyword` | A keyword of the language. |
| `function` | A function. |
| `method` | A method. |
| `field` | A field. |
| `variable` | A variable. |
| `constant` | A constant. |
| `module` | A module. |
| `type` | A type. |
| `snippet` | A piece of code with several parts. |

#### The enum `LanguageProvider.Severity` of ui

How much a diagnostic matters, which sets its color: an error, a warning or an information underlines its columns and marks its line, and a hint only shows its message.

| Value | Description |
| --- | --- |
| `error` | An error. |
| `warning` | A warning. |
| `information` | An information. |
| `hint` | A hint. |

#### The struct `LanguageProvider.Capabilities` of ui

What a provider offers, which the registry takes with it.

| Field | Type | Description |
| --- | --- | --- |
| `services` | `list<enum<Service>>` | The services that the provider answers, which the editor asks and no other. |
| `suggestionTriggers` | `string` | The characters whose typing asks for suggestions, such as a dot after a name. |
| `signatureTriggers` | `string` | The characters whose typing asks for the signature of the call, such as an opening parenthesis or a comma. |
| `cancels` | `bool` | Whether the provider hears through `cancel` the requests that the editor no longer wants. |

#### The struct `LanguageProvider.Position` of ui

A place in the text, its line and its column both counted from 1, the column in code points.

| Field | Type | Description |
| --- | --- | --- |
| `line` | `u32` | The line. |
| `column` | `u32` | The column. |

#### The struct `LanguageProvider.Request` of ui

What the editor asks about.

| Field | Type | Description |
| --- | --- | --- |
| `id` | `u64` | The id of the request, which `cancel` names. |
| `revision` | `u64` | The revision of the text, which every edit moves on. |
| `document` | `string` | The name of the document, such as `main.lua`. |
| `language` | `string` | The language of the editor. |
| `text` | `string` | The whole text, valid during the call. |
| `position` | `struct<Position>` | The caret, or the start of the selection. |
| `end` | `struct<Position>` | The end of the selection, the caret without one. |
| `trigger` | `char` | The character whose typing asked, or none when a key or a command asked. |

#### The struct `LanguageProvider.Suggestion` of ui

A suggestion that completes the word at the caret.

| Field | Type | Description |
| --- | --- | --- |
| `label` | `string` | The text that the list shows and matches what the person types with. |
| `kind` | `enum<SuggestionKind>` | What the suggestion stands for. |
| `detail` | `string` | A short detail at the end of its row, such as a signature, or empty. |
| `documentation` | `string` | The documentation that shows beside the list while the suggestion is chosen, or empty. |
| `insert` | `string` | The text that replaces the word, or empty for the label. |

#### The struct `LanguageProvider.Edit` of ui

An edit of the text of the request it answers, from one place to another.

| Field | Type | Description |
| --- | --- | --- |
| `from` | `struct<Position>` | The start of the range that the edit replaces. |
| `to` | `struct<Position>` | The end of the range. |
| `text` | `string` | The text that replaces the range. |

#### The struct `LanguageProvider.Action` of ui

A change that the provider offers for the selection, such as the fix of a diagnostic.

| Field | Type | Description |
| --- | --- | --- |
| `title` | `string` | The title that the list shows. |
| `edits` | `list<struct<Edit>>` | The edits of the action. |

#### The struct `LanguageProvider.Diagnostic` of ui

A diagnostic of a line over its columns, or of the whole line.

| Field | Type | Description |
| --- | --- | --- |
| `line` | `u32` | The line, counted from 1. |
| `from` | `u32` | The first column, counted from 1, or 0 for the whole line. |
| `to` | `u32` | The column after the last one, or 0 for the whole line. |
| `severity` | `enum<Severity>` | How much the diagnostic matters. |
| `message` | `string` | The message that shows after the line. |

#### The struct `LanguageProvider.SuggestionsAnswer` of ui

The answer to `suggest`.

| Field | Type | Description |
| --- | --- | --- |
| `suggestions` | `list<struct<Suggestion>>` | The suggestions, which the list ranks by the word at the caret. |

#### The struct `LanguageProvider.HoverAnswer` of ui

The answer to `hover`.

| Field | Type | Description |
| --- | --- | --- |
| `found` | `bool` | Whether the provider has a hint for the place. |
| `text` | `string` | The text of the hint. |
| `from` | `struct<Position>` | The start of the range that the hint describes. |
| `to` | `struct<Position>` | The end of the range, equal to its start for the word at the place. |

#### The struct `LanguageProvider.SignatureAnswer` of ui

The answer to `signature`.

| Field | Type | Description |
| --- | --- | --- |
| `found` | `bool` | Whether the caret stands in a call that the provider knows. |
| `label` | `string` | The signature, such as `move(x, y)`. |
| `parameters` | `list<string>` | The text of each parameter as the label holds it. |
| `active` | `u32` | The parameter that the caret stands in, counted from 0. |
| `documentation` | `string` | The documentation of the call, or empty. |

#### The struct `LanguageProvider.ActionsAnswer` of ui

The answer to `findActions`.

| Field | Type | Description |
| --- | --- | --- |
| `actions` | `list<struct<Action>>` | The actions, which show in a list at the caret. |

#### The struct `LanguageProvider.EditsAnswer` of ui

The answer to `format`.

| Field | Type | Description |
| --- | --- | --- |
| `edits` | `list<struct<Edit>>` | The edits, which apply as one step of undo and must not overlap. |

#### The struct `LanguageProvider.DiagnosticsAnswer` of ui

The answer to `diagnose`.

| Field | Type | Description |
| --- | --- | --- |
| `diagnostics` | `list<struct<Diagnostic>>` | The diagnostics of the text, which replace those of the answer before. |

### `haylen.ui.Guis`

A singleton service. The GUIs of the app, each a tree of nodes that the UI lays out, draws and hands the input of the player. The C++ layer calls it through `ui::GuisClient` and implements it through `ui::GuisProvider`.

In Lua: the module `haylen.ui` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `mount(tree: variant, options: struct<Mount>)` | `handle<Gui>` | `frame` | `invalid`, `stale`, `unsupported` | Builds a GUI from a tree of nodes and mounts it. The tree is a map with the `kind` of its root, its properties and its `children`, as the GUI files of the UI hold it. |
| `unmount(gui: handle<Gui>)` | Nothing | `frame` | `stale`, `failed` | Unmounts a GUI, whose handle then goes stale. A GUI whose collections bind cells refuses to unmount. |
| `set(gui: handle<Gui>, node: string, properties: variant)` | Nothing | `frame` | `invalid`, `notFound`, `stale` | Sets properties of a node of a GUI by the id of the node, which the GUI applies before it next lays out. |
| `getBounds(gui: handle<Gui>, node: string)` | `rect` | `frame` | `notFound`, `stale` | Returns the box of a node in design units, as the last layout placed it. |
| `getCount()` | `u32` | `frame` | None | Counts the mounted GUIs, those that the app mounts in any language and those of the screens of the navigation. |

#### The struct `Guis.Mount` of ui

How a GUI mounts.

| Field | Type | Description |
| --- | --- | --- |
| `placement` | `enum<Placement>` | Where the GUI lays out its root, which is `safe` or `screen`. |
| `layer` | `i32` | The layer of the GUI. GUIs draw in layer order, and GUIs on the same layer in the order they mounted. |
| `owner` | `owner` | The owner whose end unmounts the GUI at the start of the next update, or 0 for a GUI that stays until it unmounts. |

### `haylen.ui.Themes`

A singleton service. The themes that the GUIs draw with, among which the app picks the theme on screen by name. The C++ layer calls it through `ui::ThemesClient` and implements it through `ui::ThemesProvider`.

In Lua: the module `haylen.ui` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `setActive(name: string, options: struct<Change>)` | Nothing | `frame` | `invalid`, `notFound`, `unsupported` | Puts the theme of a name on screen, as the default dark and light themes or a theme that the app added. |
| `getActive()` | `string` | `frame` | None | Returns the name of the theme that the app chose. |
| `isMoving()` | `bool` | `frame` | None | Tells whether a change between two themes still moves. |

#### The struct `Themes.Change` of ui

How a change of theme reaches the screen.

| Field | Type | Description |
| --- | --- | --- |
| `seconds` | `f32` | How long the change moves every value of the theme on screen to the new theme, or 0 to change at once. Reduced motion of the system changes at once. |

### `haylen.ui.Navigation`

A singleton service. The navigation between the screens of the app: its stacks, tabs, splits, presentations and messages. The C++ layer calls it through `ui::NavigationClient` and implements it through `ui::NavigationProvider`.

In Lua: the module `haylen.ui` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `canGoBack()` | `bool` | `frame` | `failed` | Tells whether a back of the system would act inside the app, such as popping a stack or dismissing a presentation, instead of leaving it. |
| `goBack()` | `bool` | `frame` | `failed` | Goes back through the layers from the top, as the back of the system does. A failure of the `back` hook of a screen fails the call. |
| `showMessage(properties: variant)` | Nothing | `frame` | `invalid` | Shows a message above every GUI, from a map of the properties of the message, such as `text` and `style`, which names a built-in style or one that `haylen.ui.MessageStyles` holds. |
| `createStack(options: struct<Stack>)` | `handle<Stack>` | `frame` | `invalid`, `notFound`, `stale`, `unsupported` | Creates a stack that shows the screen on its top in the area of a node of a GUI and moves the screens of each change there while the GUI around it stays. |
| `push(stack: handle<Stack>, screen: object<Screen>, transition: struct<Transition>)` | Nothing | `frame` | `invalid`, `stale`, `unsupported` | Puts a screen on top of a stack. |
| `pop(stack: handle<Stack>, transition: struct<Transition>)` | Nothing | `frame` | `invalid`, `stale`, `unsupported` | Takes the screen on top of a stack away, unless it is the root. |
| `popToRoot(stack: handle<Stack>, transition: struct<Transition>)` | Nothing | `frame` | `invalid`, `stale`, `unsupported` | Takes every screen of a stack but its root away. |
| `replace(stack: handle<Stack>, screen: object<Screen>, transition: struct<Transition>)` | Nothing | `frame` | `invalid`, `stale`, `unsupported` | Puts a screen in place of the screen on top of a stack. |
| `closeStack(stack: handle<Stack>)` | Nothing | `frame` | `stale` | Closes a stack and removes its screens, whose handle then goes stale. |
| `createTabs(options: struct<Tabs>)` | `handle<Tabs>` | `frame` | `invalid`, `notFound`, `stale`, `unsupported` | Creates tabs that each keep a stack of their own in the area of a node of a GUI, where only the stack of the selected tab shows. |
| `selectTab(tabs: handle<Tabs>, id: string)` | Nothing | `frame` | `notFound`, `stale` | Shows the stack of a tab, or pops it to its root when the tab already shows. |
| `getTabStack(tabs: handle<Tabs>, id: string)` | `handle<Stack>` | `frame` | `notFound`, `stale` | Returns the stack of a tab, which `push` and the other changes of a stack take. |
| `closeTabs(tabs: handle<Tabs>)` | Nothing | `frame` | `stale` | Closes tabs and their stacks, whose handles then go stale. |
| `createSplit(options: struct<Split>)` | `handle<Split>` | `frame` | `invalid`, `notFound`, `stale`, `unsupported` | Creates a split that shows a list and its detail in two areas, or as one stack while it is collapsed. |
| `showDetail(split: handle<Split>, screen: object<Screen>, transition: struct<Transition>)` | Nothing | `frame` | `invalid`, `stale`, `unsupported` | Shows a screen as the detail of a split in place of the detail before it. |
| `clearDetail(split: handle<Split>, transition: struct<Transition>)` | Nothing | `frame` | `invalid`, `stale`, `unsupported` | Takes the detail of a split away, so it shows its placeholder. |
| `setSplitLayout(split: handle<Split>, layout: enum<SplitLayout>)` | Nothing | `frame` | `stale` | Expands or collapses a split, such as when the layout of the app leaves no room for the detail area. |
| `getSplitStack(split: handle<Split>)` | `handle<Stack>` | `frame` | `stale` | Returns the stack of the list of a split, which holds the detail screens too while the split is collapsed. |
| `closeSplit(split: handle<Split>)` | Nothing | `frame` | `stale` | Closes a split and its stacks, whose handle then goes stale. |
| `present(options: struct<Presentation>)` | `handle<Presentation>` | `frame` | `invalid`, `notFound`, `stale`, `unsupported` | Shows a screen over every GUI as a sheet, a full screen cover, a dialog, a drawer or a popover. |
| `dismiss(presentation: handle<Presentation>)` | Nothing | `frame` | `stale` | Dismisses a presentation with its transition, whose handle goes stale once it left. |

#### The enum `Navigation.SplitLayout` of ui

How a split lays out its list and its detail.

| Value | Description |
| --- | --- |
| `expanded` | The list and the detail show side by side in their areas. |
| `collapsed` | The detail screens move on top of the list in its area, as one stack. |

#### The enum `Navigation.SheetSize` of ui

How a sheet shows on a wide screen.

| Value | Description |
| --- | --- |
| `form` | A card in the middle. |
| `page` | A page that rests at its detents along the bottom. |

#### The enum `Navigation.DetentKind` of ui

What the height of a detent follows.

| Value | Description |
| --- | --- |
| `medium` | About half the screen. |
| `large` | Nearly the whole screen. |
| `fit` | The height that the screen measures. |
| `height` | A height in UI units. |

#### The enum `Navigation.Grabber` of ui

Whether a sheet shows its grabber.

| Value | Description |
| --- | --- |
| `automatic` | Shown while the sheet has more than one detent. |
| `shown` | Always shown. |
| `hidden` | Never shown. |

#### The struct `Navigation.Transition` of ui

How the screens of a change move.

| Field | Type | Description |
| --- | --- | --- |
| `effect` | `string` | The name of an effect of `haylen.ui.NavigationEffects`, such as `slide`, `fade`, `rise` or `none`, or empty for the effect of the change, such as a slide for a stack and a rise for a sheet. |
| `duration` | `f32` | The seconds the change takes, or 0 for the duration of the engine. |

#### The struct `Navigation.Stack` of ui

How a stack shows its screens.

| Field | Type | Description |
| --- | --- | --- |
| `gui` | `handle<Gui>` | The handle of the mounted GUI whose node holds the area. |
| `node` | `string` | The id of the node whose area the screens of the stack fill. |
| `root` | `object<Screen>` | The screen at the bottom of the stack, or no object for a stack that starts empty. |
| `owner` | `owner` | The owner whose end closes the stack, or 0 for a stack that stays until it closes. |

#### The struct `Navigation.Tab` of ui

A tab and the root screen of its stack.

| Field | Type | Description |
| --- | --- | --- |
| `id` | `string` | The id of the tab. |
| `root` | `object<Screen>` | The screen at the bottom of the stack of the tab, which builds its GUI the first time the tab shows. |

#### The struct `Navigation.Tabs` of ui

How tabs show their stacks.

| Field | Type | Description |
| --- | --- | --- |
| `gui` | `handle<Gui>` | The handle of the mounted GUI whose node holds the area. |
| `node` | `string` | The id of the node whose area the stack of the selected tab fills. |
| `tabs` | `list<struct<Tab>>` | The tabs in their order. |
| `selected` | `string` | The id of the tab that shows first. |
| `owner` | `owner` | The owner whose end closes the tabs, or 0 for tabs that stay until they close. |

#### The struct `Navigation.Split` of ui

How a split shows a list and its detail.

| Field | Type | Description |
| --- | --- | --- |
| `primaryGui` | `handle<Gui>` | The handle of the mounted GUI whose node holds the area of the list. |
| `primaryNode` | `string` | The id of the node whose area the list fills. |
| `detailGui` | `handle<Gui>` | The handle of the mounted GUI whose node holds the area of the detail. |
| `detailNode` | `string` | The id of the node whose area the detail fills. |
| `root` | `object<Screen>` | The screen of the list. |
| `placeholder` | `object<Screen>` | The screen that the detail area shows while nothing is picked, or no object to leave the area empty. The split shows the same object each time it shows a placeholder again. |
| `layout` | `enum<SplitLayout>` | Whether the split starts expanded or collapsed. |
| `owner` | `owner` | The owner whose end closes the split, or 0 for a split that stays until it closes. |

#### The struct `Navigation.Detent` of ui

A height a sheet rests at.

| Field | Type | Description |
| --- | --- | --- |
| `kind` | `enum<DetentKind>` | What the height follows. |
| `height` | `f32` | The height in UI units above the bottom of the safe area, for the kind `height`. |

#### The struct `Navigation.Presentation` of ui

How a screen shows over every GUI.

| Field | Type | Description |
| --- | --- | --- |
| `screen` | `object<Screen>` | The screen that the presentation shows. |
| `style` | `string` | The name of a style of `haylen.ui.PresentationStyles`, such as `sheet`, `fullScreen`, `dialog`, `drawer`, `popover` or a style that a plugin added, or empty for a sheet. |
| `transition` | `struct<Transition>` | How the presentation arrives and leaves. |
| `dismissible` | `bool` | Whether the person dismisses it with a tap on the backdrop, a drag, Escape or the system back. |
| `modal` | `bool` | Whether it takes the input and the focus of everything under it, which only a sheet may give up. |
| `color` | `color` | The color of the surface, or a transparent color for the color of the theme. |
| `blur` | `f32` | The radius in UI units that blurs what lies behind the surface, or 0 for the blur of the theme. |
| `opacity` | `f32` | How much of the color of the surface covers what lies behind it, up to 1, or 0 for the opacity of the theme. |
| `maxWidth` | `f32` | The widest form sheet of a wide screen in UI units, or 0 for the width of the engine. |
| `maxHeight` | `f32` | The tallest form sheet of a wide screen in UI units, or 0 for the height of the engine. |
| `size` | `enum<SheetSize>` | How a sheet shows on a wide screen. |
| `detents` | `list<struct<Detent>>` | The heights a sheet rests at from the lowest to the highest, or none for one detent that fills nearly the whole screen. |
| `detent` | `u32` | The index of the detent the sheet opens at. |
| `grabber` | `enum<Grabber>` | Whether a sheet shows its grabber. |
| `width` | `f32` | The width of a popover and of a drawer in UI units, or 0 for the width of the engine. |
| `anchorGui` | `handle<Gui>` | The handle of the mounted GUI of the node that a popover points at, or 0 for no anchor. |
| `anchorNode` | `string` | The id of the node that a popover points at. |
| `owner` | `owner` | The owner whose end dismisses the presentation at once, or 0 for a presentation that stays until it is dismissed. |

### `haylen.ui.NavigationEffects`

A registry service. The effects that the transitions of the navigation name, the built-in `slide`, `fade`, `rise` and `none` and those that the app and its plugins add. The effect added last for a name answers, so a plugin covers a built-in effect, and the one before it answers again once it leaves. A transition that started keeps its effect and ends at once if that effect leaves before it ends. The C++ layer calls it through `ui::NavigationEffectsClient` and implements it through `ui::NavigationEffectsProvider`.

In Lua: the module `haylen.ui` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `add(name: string, effect: object<NavigationEffect>, owner: owner)` | `handle<NavigationEffect>` | `frame` | `invalid`, `unsupported`, `stale` | Adds an effect under a name and an owner whose end removes it. |
| `remove(effect: handle<NavigationEffect>)` | Nothing | `frame` | `stale` | Removes an effect, so its name answers with the effect added before it. |

### `haylen.ui.PresentationStyles`

A registry service. The styles that presentations name, the built-in `sheet`, `fullScreen`, `dialog`, `drawer` and `popover` and those that the app and its plugins add. The style added last for a name answers, so a plugin covers a built-in style, and the one before it answers again once it leaves. A presentation keeps the style it was presented with and leaves at once if that style leaves before it. The C++ layer calls it through `ui::PresentationStylesClient` and implements it through `ui::PresentationStylesProvider`.

In Lua: the module `haylen.ui` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `add(name: string, style: object<PresentationStyle>, owner: owner)` | `handle<PresentationStyle>` | `frame` | `invalid`, `unsupported`, `stale`, `failed` | Adds a style under a name and an owner whose end removes it. The service reads the traits of the style as it adds it. |
| `remove(style: handle<PresentationStyle>)` | Nothing | `frame` | `stale` | Removes a style, so its name answers with the style added before it. |

### `haylen.ui.MessageStyles`

A registry service. The styles that messages name, the built-in `toast`, `snackbar` and `banner` and those that the app and its plugins add. The style added last for a name answers, so a plugin covers a built-in style, and the one before it answers again once it leaves. A message keeps the traits of its style from the moment it is shown, so a style that leaves changes no message that shows. The C++ layer calls it through `ui::MessageStylesClient` and implements it through `ui::MessageStylesProvider`.

In Lua: the module `haylen.ui` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `add(name: string, style: object<MessageStyle>, owner: owner)` | `handle<MessageStyle>` | `frame` | `invalid`, `unsupported`, `stale`, `failed` | Adds a style under a name and an owner whose end removes it. The service reads the traits of the style as it adds it. |
| `remove(style: handle<MessageStyle>)` | Nothing | `frame` | `stale` | Removes a style, so its name answers with the style added before it. |

### `haylen.ui.ComponentKinds`

A registry service. The kinds of nodes that plugins add to the UI, which the trees of the GUIs name like the built-in kinds, such as `{"kind": "gauge", "level": 0.5}`, and the kinds that replace a built-in kind of the same name while they live. The C++ layer calls it through `ui::ComponentKindsClient` and implements it through `ui::ComponentKindsProvider`.

In Lua: the module `haylen.ui` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `add(kind: string, description: struct<Description>, component: object<ComponentKind>, owner: owner)` | `handle<ComponentKind>` | `frame` | `invalid`, `notFound`, `stale`, `unsupported` | Adds a kind under an owner whose end removes it, after which trees no longer build it while its nodes on screen stay until their GUI unmounts. Every property of the registered type becomes a property of the kind, which lays the node out again and paints it when it changes. A kind that replaces a built-in kind builds every node of that name until it leaves, when the built-in kind builds them again. |
| `remove(component: handle<ComponentKind>)` | Nothing | `frame` | `stale` | Removes a kind. |

#### The struct `ComponentKinds.Description` of ui

What the nodes of a kind are: the type of their properties, the children they hold, the parts, style properties and variants that styles name, whether the focus reaches them and what makes them a control.

| Field | Type | Description |
| --- | --- | --- |
| `type` | `u32` | The id of the registered type of the objects of the nodes, which `haylen.core.Types` gave. |
| `childLimit` | `u32` | How many children a node holds, where 0 makes a leaf. |
| `parts` | `list<string>` | The names of the parts that the styles of the theme give a look, such as `track` and `knob`, which the painter of the node draws. |
| `styleProperties` | `variant` | The values of the style that the kind declares for itself, a map from the name of each to its initial value, a color as the styles write it, such as `accent` or `#FFE5484D`, or a number, which the styles of the kind and of the theme set under `properties`, or nothing. |
| `styles` | `variant` | The style of the kind, a map with the `style` of the kind and its `variants` by name, in the form of the component styles of a theme, which the styles of the theme apply over, or nothing. |
| `focusable` | `bool` | Whether the focus reaches the nodes, from the keys, the gamepads, the remotes, a press and the screen readers. |
| `replaces` | `bool` | Whether the kind replaces the built-in kind of its name while it lives. |
| `control` | `object<ComponentControl>` | What makes the nodes a control, or an absent object for nodes that only lay out and paint. |

### `haylen.ui.Layers`

A registry service. The layers that plugins add to the layer stack of the UI. The C++ layer calls it through `ui::LayersClient` and implements it through `ui::LayersProvider`.

In Lua: the module `haylen.plugins` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `add(layer: object<Layer>, order: i32, owner: owner)` | `handle<Layer>` | `frame` | `invalid`, `stale` | Adds a layer at an order under an owner whose end removes it. |
| `remove(layer: handle<Layer>)` | Nothing | `frame` | `stale` | Removes a layer. |

### `haylen.ui.AccessibilityProviders`

A registry service. The providers of what screen readers read for what plugins draw without nodes of the UI. The C++ layer calls it through `ui::AccessibilityProvidersClient` and implements it through `ui::AccessibilityProvidersProvider`.

In Lua: the module `haylen.plugins` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `add(label: string, provider: object<AccessibilityProvider>, owner: owner)` | `handle<AccessibilityProvider>` | `frame` | `invalid`, `stale` | Adds a provider under an owner whose end removes it, whose elements join the tree of the UI as a group. |
| `remove(provider: handle<AccessibilityProvider>)` | Nothing | `frame` | `stale` | Removes a provider. |

### `haylen.ui.TextInputSessions`

A registry service. The fields of text that plugins draw themselves, which take the text input of the platform from the fields of the GUIs while their session lasts, one at a time. The C++ layer calls it through `ui::TextInputSessionsClient` and implements it through `ui::TextInputSessionsProvider`.

In Lua: the module `haylen.plugins` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `add(field: struct<platform.TextInput.Field>, session: object<TextInputSession>, owner: owner)` | `handle<TextInputSession>` | `frame` | `invalid`, `stale`, `unsupported` | Begins the session of a field, which ends the session of any other field of a plugin and the editing of the fields of the GUIs and asks the platform for its text input, until the session is removed, its owner ends or the editing ends. Where the platform has no native field, as on the desktops, the session edits the text from the characters and the keys of the window, with the input methods of the system, as a field of the GUIs does. |
| `update(session: handle<TextInputSession>, field: struct<platform.TextInput.Field>)` | Nothing | `frame` | `invalid`, `stale`, `unsupported` | Tells the platform what changed of the field of a session, such as its text that the plugin changed itself, with a revision that grew, or its place. |
| `remove(session: handle<TextInputSession>)` | Nothing | `frame` | `stale` | Ends a session, which closes the text input of the platform while the field of the session still holds it. |

### `haylen.ui.LanguageProviders`

A registry service. The providers of the language services of the code editors, each for the name of a language that the editors take from their `language` or the extension of their document. The provider added last for a language answers, and the one before it answers again once it leaves. The C++ layer calls it through `ui::LanguageProvidersClient` and implements it through `ui::LanguageProvidersProvider`.

In Lua: the module `haylen.ui` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `add(language: string, provider: object<LanguageProvider>, capabilities: struct<LanguageProvider.Capabilities>, owner: owner)` | `handle<LanguageProvider>` | `frame` | `invalid`, `unsupported`, `stale` | Adds a provider for a language under an owner whose end removes it. |
| `remove(provider: handle<LanguageProvider>)` | Nothing | `frame` | `stale` | Removes a provider, so the editors of its language ask the one added before it. |

## The context viewport

The viewport of the engine, which the built-in plugin `haylen.viewport` provides: how the fixed design space of the app maps onto the framebuffer of its window, by the scaling policy and the design size of the app, the shape and orientation of the window and its safe area.

The Lua modules that bind the context through its clients, whose names follow the verbs of the Lua API: `haylen.viewport`.

#### The enum `ScalingPolicy` of viewport

How the design space maps onto the framebuffer.

| Value | Description |
| --- | --- |
| `fit` | Shows the whole design area with letterbox bars. |
| `fill` | Fills the screen and crops the design area. |
| `stretch` | Fills the screen with non-uniform scaling. |
| `expand` | Keeps the design area whole and centered, and extends the visible area to fill the screen. |
| `pixelPerfect` | Fits the design area with integer scale factors only, or integer divisors on framebuffers smaller than the design area. |
| `fitWidth` | Fits the design width to the screen, and extends or crops the visible area above and below the centered design area. |
| `none` | Scales nothing: a design unit is a point of the screen, and the visible area starts at the top left of the design area and grows with the window. |

### `haylen.viewport.Viewport`

A singleton service. Maps the design space of the app onto the framebuffer of its window, again at the start of every frame and whenever the scaling, the design size or the safe area changes. The C++ layer calls it through `viewport::ViewportClient` and implements it through `viewport::ViewportProvider`.

In Lua: the module `haylen.viewport` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `getMapping()` | `struct<Mapping>` | `frame` | None | Returns how the design space maps onto the framebuffer. |
| `setScaling(scaling: enum<ScalingPolicy>)` | Nothing | `frame` | None | Maps the design space with another scaling policy, at once. |
| `setDesignSize(size: vec2)` | Nothing | `frame` | `invalid` | Maps another design size, at once. |
| `toDesign(point: vec2)` | `vec2` | `frame` | None | Converts a point of the framebuffer into design space. |
| `toFramebuffer(point: vec2)` | `vec2` | `frame` | None | Converts a point of the design space into the framebuffer. |

#### The struct `Viewport.Mapping` of viewport

How the design space maps onto the framebuffer now.

| Field | Type | Description |
| --- | --- | --- |
| `framebufferSize` | `vec2` | The size of the framebuffer in pixels. |
| `designSize` | `vec2` | The size of the design area in design units, turned with the screen for an app that takes any orientation. |
| `scaling` | `enum<ScalingPolicy>` | The policy that maps the design area. |
| `pixelRect` | `rect` | The region of the framebuffer, in whole pixels, that receives the visible design rectangle. |
| `visibleRect` | `rect` | The region of the design space that the screen shows, which can exceed the design area. |
| `safeRect` | `rect` | The visible region of the design space that the safe area leaves free. |

## The context xr

The XR of the engine, which the built-in plugin `haylen.xr` provides: the runtimes of XR that the engine, the platforms and plugins add, such as the `inline` runtime of every window, WebXR of a browser or the AR of a phone, and the sessions that an app opens on them, whose frames the runtime paces with the poses that it predicts for the moment each frame shows.

The Lua modules that bind the context through its clients, whose names follow the verbs of the Lua API: `haylen.xr`.

### `haylen.xr.Runtime`

An interface. A runtime of XR, which a plugin adds to `Runtimes`: it tells whether it runs a mode of session and opens the sessions of that mode. The engine asks the runtimes in the order they were added, the last one first, so a plugin that adds a runtime for a mode serves that mode before the runtimes of the engine. The C++ layer calls it through `xr::RuntimeClient` and implements it through `xr::RuntimeProvider`.

In Lua: the module `haylen.xr` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `getName()` | `string` | `frame` | None | Returns the name of the runtime, such as `inline` or `webXr`, which the answers of the engine name. |
| `getSupport(mode: enum<Mode>, done: callback<Support>)` | Nothing | `frame` | `failed` | Tells whether the runtime runs a mode, and calls the callback once on the frame thread with the answer, at once or once the system answered. |
| `open(request: struct<Request>, events: callback<Session.Event>, tracking: object<Tracking>)` | `object<Session>` | `frame` | `invalid`, `unsupported`, `failed` | Opens a session and answers it at once in the state `idle`, which reports its states from then on through the callback on the frame thread, such as `ready` once the system made it, or why the runtime could not open it. |

#### The enum `Runtime.Mode` of xr

What a session shows.

| Value | Description |
| --- | --- |
| `inline` | The view of the session draws inside the window of the app, as any other view, with the pose of the viewer that the runtime tracks or none. |
| `immersiveVr` | The views of the session fill a headset and hide the world around the person. |
| `immersiveAr` | The views of the session draw over the world around the person, through the passthrough of a headset or the camera of a phone. |

#### The enum `Runtime.SupportState` of xr

Whether the runtime runs a mode, in the vocabulary of the answers of the system.

| Value | Description |
| --- | --- |
| `granted` | The runtime opens sessions of the mode. |
| `prompt` | The runtime opens sessions of the mode once the person agrees, such as a browser that asks inside a gesture of the person. |
| `denied` | The person or the system refused sessions of the mode to the app. |
| `unsupported` | The runtime has no sessions of the mode, such as a device without a headset. |

#### The enum `Runtime.ActionType` of xr

What an action of the app reads.

| Value | Description |
| --- | --- |
| `button` | A value from 0 to 1, such as a trigger or a button. |
| `axis` | A value from -1 to 1. |
| `vector` | Two values from -1 to 1, such as a thumbstick. |

#### The struct `Runtime.Support` of xr

Whether the runtime runs a mode, which stays valid while the callback runs.

| Field | Type | Description |
| --- | --- | --- |
| `state` | `enum<SupportState>` | Whether the runtime runs the mode. |
| `reason` | `string` | The sentence that says why the runtime does not grant the mode and what the person or the developer can do, or an empty text for `granted`. |

#### The struct `Runtime.ActionBinding` of xr

A binding of an action of the action map of the app to a control of the controller of a hand.

| Field | Type | Description |
| --- | --- | --- |
| `action` | `string` | The name of the action. |
| `type` | `enum<ActionType>` | What the action reads. |
| `handedness` | `enum<Session.Handedness>` | The hand of the controller, `left` or `right`. |
| `control` | `string` | The control of the standard mapping of XR controllers, such as `trigger`, `thumbstick` or `primaryTouch`. |

#### The struct `Runtime.Request` of xr

The session that an app asks for.

| Field | Type | Description |
| --- | --- | --- |
| `mode` | `enum<Mode>` | What the session shows. |
| `space` | `enum<Session.Space>` | The space that the poses of the views of the session are in. |
| `required` | `list<string>` | The features that the session needs, by the names of the runtime, which the runtime refuses the session without. |
| `optional` | `list<string>` | The features that the session uses where the runtime has them. |
| `actions` | `list<struct<ActionBinding>>` | The bindings of the actions of the app to the controls of the controllers, which a runtime that binds actions itself, such as OpenXR, reads as actions of its own that the person may bind again in the system, while the other runtimes leave them to the controls of the sources of input. |

### `haylen.xr.Session`

An interface. A session of XR that a runtime opened, which reports its states through the callback that `open` took, on the frame thread. While the session runs, the platform plays the frames of the engine at the pace of the runtime, and in every frame the engine reads the frame of the runtime with `beginFrame` before the app updates, the views of that frame with `getView` and the places of its spaces with `locate`, all at the moment that the frame shows, and hands the frame back with `endFrame` once it drew. The one who opened it lets it go once with `release`, which ends the session without reporting anything more, and no call reaches it after that. The C++ layer calls it through `xr::SessionClient` and implements it through `xr::SessionProvider`.

In Lua: the module `haylen.xr` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `getState()` | `enum<State>` | `frame` | None | Returns where the session is in its life. |
| `beginFrame()` | `struct<Frame>` | `frame` | `failed` | Reads the frame of the runtime that the frame of the engine draws, with the moment that the runtime predicts it shows. The engine calls it once in every frame while the session runs, before the app updates. |
| `getView(index: u32)` | `struct<View>` | `frame` | `invalid` | Returns a view of the frame that `beginFrame` read. |
| `getTarget(index: u32)` | `struct<Target>` | `frame` | `invalid`, `failed` | Returns the image that the engine draws a view of the frame that `beginFrame` read into. The engine draws every view of a frame that the person sees before `endFrame`, and draws nothing of a frame that nobody sees. |
| `addLayer(shape: struct<LayerShape>)` | `u64` | `frame` | `invalid`, `unsupported`, `failed` | Adds a composition layer that the runtime draws over the views of every frame from then on, over the layers added before it, and answers its number. A runtime without composition layers answers `unsupported`, and the engine then draws the layer into the views itself. |
| `updateLayer(layer: u64, shape: struct<LayerShape>)` | Nothing | `frame` | `invalid`, `unsupported`, `failed` | Moves a layer or changes the size of its shape from the next frame on, while its kind, its layout, its space and the size of its image stay. |
| `getLayerTarget(layer: u64, face: u32)` | `struct<Target>` | `frame` | `invalid`, `failed` | Returns the image that the app draws a layer into for the frame that `beginFrame` read, while the person sees that frame. A layer keeps showing the image that it showed last in a frame whose image nobody asked for. |
| `removeLayer(layer: u64)` | Nothing | `frame` | `invalid` | Removes a layer, which the runtime draws no more from the next frame on. |
| `locate(space: enum<Space>, base: enum<Space>)` | `struct<Location>` | `frame` | `unsupported` | Tells where a space is in another one at the moment that the frame of `beginFrame` shows, such as the viewer in the floor of the room. |
| `getBoundsCount()` | `u32` | `frame` | None | Reads the bounds of the area that the person set up to walk in, a polygon on the floor of the space `stage`, and returns its points, which `getBoundsPoint` then returns, 0 where the runtime knows no bounds or the session did not ask for `stage`. |
| `getBoundsPoint(index: u32)` | `vec2` | `frame` | `invalid` | Returns a point of the bounds that `getBoundsCount` read last, in meters on the floor of the space `stage`, as its `x` and its `z`. |
| `getInputCount()` | `u32` | `frame` | None | Returns the sources of input of the frame that `beginFrame` read, which a person adds by taking a controller, raising a hand or touching the screen and removes by putting it away. |
| `getInputSource(index: u32)` | `struct<InputSource>` | `frame` | `invalid` | Returns the state of a source of input of the frame that `beginFrame` read. |
| `getInputProfile(index: u32)` | `string` | `frame` | `invalid` | Returns the profile of a source of input of the frame that `beginFrame` read, the name of the kind of controller in the registry of input profiles of XR, such as `oculus-touch-v3` or `generic-trigger-squeeze-thumbstick`, empty where the runtime does not tell it. |
| `pulse(input: u64, strength: f32, seconds: f32)` | Nothing | `frame` | `invalid`, `unsupported`, `failed` | Runs the motor of a source of input for a while, where a strength of 0 stops it. |
| `requestModels(extensions: list<string>)` | Nothing | `frame` | `failed` | Asks the runtime for the models of the controllers that the person holds, which it reports from the next `beginFrame` on where it draws them, in files of glTF that need no extension of glTF but those named. A runtime without models of its own reports none. |
| `getModelCount()` | `u32` | `frame` | None | Returns the models of controllers of the frame that `beginFrame` read, none before `requestModels` and on a runtime without models of its own. |
| `getModel(index: u32)` | `struct<Model>` | `frame` | `invalid` | Returns a model of a controller of the frame that `beginFrame` read. |
| `getModelData(model: u64)` | `bytes` | `frame` | `notFound`, `failed` | Returns the file of a model, a binary file of glTF, which stays the same while the runtime offers the model. |
| `getModelNodeName(model: u64, node: u32)` | `string` | `frame` | `notFound`, `invalid` | Returns the name of a node of a model that moves, the name of the node in its file. |
| `getModelNode(model: u64, node: u32)` | `struct<ModelNode>` | `frame` | `notFound`, `invalid` | Returns the state of a node of a model that moves in the frame that `beginFrame` read. |
| `getActionCount()` | `u32` | `frame` | None | Returns the actions of the app that the runtime reads itself from the bindings of the request, none on a runtime that leaves them to the controls of the sources of input. |
| `getActionName(index: u32)` | `string` | `frame` | `invalid` | Returns the name of an action of the app that the runtime reads itself. |
| `getActionState(index: u32)` | `struct<ActionState>` | `frame` | `invalid` | Returns the state of an action of the app in the frame that `beginFrame` read, which rests while the session has no focus. |
| `getFeatureCount()` | `u32` | `frame` | None | Returns how many features the runtime enabled for the session, of those that the request named and those that the extensions of the app asked for. |
| `getFeature(index: u32)` | `string` | `frame` | `invalid` | Returns a feature that the runtime enabled for the session, by its camelCase name of the engine, such as `handTracking`. |
| `getBlendModeCount()` | `u32` | `frame` | None | Returns how many ways of mixing the views with the world the device of the session offers. |
| `getOfferedBlendMode(index: u32)` | `enum<BlendMode>` | `frame` | `invalid` | Returns a way of mixing the views with the world that the device of the session offers. |
| `getBlendMode()` | `enum<BlendMode>` | `frame` | None | Returns how the device mixes the views of the frames with the world. |
| `setBlendMode(mode: enum<BlendMode>)` | Nothing | `frame` | `invalid`, `unsupported` | Mixes the views of the next frames with the world in another of the ways that the device offers. |
| `addAnchor(pose: struct<Pose>)` | `u64` | `frame` | `invalid`, `unsupported`, `failed` | Fixes a place of the space of the session to the world, which the runtime follows as it learns more of the world and publishes with `Tracking.setAnchor` under the number that it returns, while a runtime that tracks no anchors answers `unsupported` and the engine keeps the place where it is. |
| `removeAnchor(anchor: u64)` | Nothing | `frame` | `invalid` | Lets go of an anchor that `addAnchor` made, which the runtime no longer follows nor publishes. |
| `addHitTest(test: struct<HitTest>)` | `u64` | `frame` | `invalid`, `unsupported` | Casts a ray into the world around the person in every frame from the next `beginFrame` on, whose hits the runtime publishes with `Tracking.setHits` under the number that it returns, while a runtime that finds no surfaces of the world answers `unsupported`. |
| `removeHitTest(test: u64)` | Nothing | `frame` | `invalid` | Stops a hit test that `addHitTest` started, whose hits the runtime publishes no more. |
| `getNative(name: string)` | `u64` | `frame` | `notFound` | Returns a handle of the system behind the session by its name, such as `openxr.instance`, `openxr.session` or `openxr.getInstanceProcAddr`, which the extensions of plugins call the API of the system with, as the guide of XR lists for every runtime. |
| `endFrame()` | Nothing | `frame` | `failed` | Hands the frame of `beginFrame` back to the runtime once the engine drew it. |
| `getFrameRateCount()` | `u32` | `frame` | None | Returns how many frame rates the runtime offers the session, 0 where it picks the rate itself. |
| `getOfferedFrameRate(index: u32)` | `f32` | `frame` | `invalid` | Returns a frame rate that the runtime offers the session. |
| `getFrameRate()` | `f32` | `frame` | None | Returns the frame rate that the session runs at, or 0 where the runtime does not tell it. |
| `requestFrameRate(rate: f32)` | Nothing | `frame` | `invalid`, `unsupported`, `failed` | Asks the runtime to run the session at one of the frame rates that it offers, which the session takes once the runtime changed it. |
| `requestViewScale(scale: f32)` | Nothing | `frame` | `invalid`, `unsupported` | Asks the runtime to draw the views of the next frames at a share of their recommended size, which the `scale` of each view tells once the runtime took it, so an app that misses frames draws fewer pixels. |
| `getFoveation()` | `f32` | `frame` | None | Returns how much the edges of the views lose of their resolution, from 0 for none to 1 for the most that the runtime offers. |
| `setFoveation(level: f32)` | Nothing | `frame` | `invalid`, `unsupported` | Sets how much the edges of the views lose of their resolution, which the lenses of a headset blur anyway, so the GPU draws fewer pixels there, such as the fixed foveation of a headset. |
| `setDepthRange(nearPlane: f32, farPlane: f32)` | Nothing | `frame` | None | Tells the runtime the distances of the planes that the depth of the views of the frame spans, in reversed depth, 1 on the near plane and 0 on the far plane, which a runtime that reprojects the frame by the depth of its views reads, while one that takes no depth has nothing to do with it. The engine calls it in every frame that it draws, before `endFrame`. |
| `close()` | Nothing | `frame` | None | Asks the runtime to end the session, which reports `stopping` and then `ended`. |
| `release()` | Nothing | `frame` | None | Ends the session without reporting anything more and lets the object go. |

#### The enum `Session.HitKind` of xr

What a ray of a hit test meets in the world around the person.

| Value | Description |
| --- | --- |
| `plane` | A plane that the runtime tracks, such as the floor or a table. |
| `point` | A point of the world that the runtime found in the images of its cameras, without a plane around it. |
| `mesh` | A mesh of the world that the runtime tracks. |
| `depth` | A point that the depth of the cameras of the device measures, which the runtime knows before it tracks a plane there. |
| `surface` | A surface of the world whose kind the runtime does not tell, as a browser does, which a hit test never names among its kinds. |

#### The enum `Session.State` of xr

Where the session is in its life.

| Value | Description |
| --- | --- |
| `idle` | The runtime opens the session, which shows nothing yet. |
| `ready` | The system made the session, which runs its frames once the platform starts them. |
| `running` | The runtime paces the frames of the session, which the person does not see yet. |
| `visible` | The person sees the frames of the session, which has no input, such as while a menu of the system covers it. |
| `focused` | The person sees the frames of the session, which receives the input. |
| `stopping` | The session ends, such as when the person takes the headset off or the app closed it, and draws no more frames. |
| `lost` | The runtime lost the device of the session, such as a headset that was unplugged, and the session ends. |
| `ended` | The session ended and reports nothing more. |

#### The enum `Session.Space` of xr

A space of reference in meters, whose origin and axes the runtime tracks.

| Value | Description |
| --- | --- |
| `local` | The place of the viewer when the session began, which suits a person who stays seated or standing. |
| `localFloor` | The place of the viewer when the session began, on the floor under it. |
| `stage` | The middle of the area that the person set up to walk in, on its floor. |
| `unbounded` | A space that the person walks through without bounds, such as a whole house. |
| `viewer` | The head of the person or the device that the person holds, which moves with them. |

#### The enum `Session.EventKind` of xr

What happened to the session.

| Value | Description |
| --- | --- |
| `stateChanged` | The session took the state that the event carries. |
| `denied` | The person or the system refused the session, for the reason that the event carries, and the session reports nothing more. |
| `unsupported` | The runtime lacks a feature that the session needs, which the event names, and the session reports nothing more. |
| `failed` | The runtime could not open the session, for the reason that the event carries, and the session reports nothing more. |
| `boundsChanged` | The runtime has other bounds of the area that the person walks in, such as once the session runs or after the person set the area up again, which `getBoundsCount` reads, while the state of the session stays. |

#### The enum `Session.TargetKind` of xr

What the image of a view is.

| Value | Description |
| --- | --- |
| `window` | The window of the app, which an inline session draws into like any view of the screen. |
| `texture` | A texture of the graphics API, or a layer of an array of textures, which the runtime owns and shows. |
| `framebuffer` | A framebuffer of OpenGL, OpenGL ES or WebGL2 whose attachments the runtime keeps, which only passes of their own draw into, such as the framebuffer of the WebGL layer of a session of WebXR. |
| `cube` | A face of a cube texture of the graphics API, whose six layers are its faces in the order positive x, negative x, positive y, negative y, positive z and negative z, such as the image of a cube layer. |

#### The enum `Session.LayerKind` of xr

The shape that a composition layer shows its image on, which the runtime draws over the views of the session with the image sampled once, so text and pictures on it stay sharper than in the views.

| Value | Description |
| --- | --- |
| `quad` | A flat rectangle of the width and the height in meters, centered on its pose and facing positive z, such as a panel of text or a video screen. |
| `cylinder` | A section of the inside of a cylinder around the y axis of its pose, centered on negative z, of the radius and the central angle with the aspect ratio of its width to its height, such as a curved screen that keeps every part at the same distance. |
| `equirect` | A section of the inside of a sphere around its pose with an equirectangular image, of the radius, or infinitely far for a radius of 0, centered on negative z and spanning the central horizontal angle and from the lower to the upper vertical angle, such as a photo or a video of 360 degrees. |
| `cube` | The inside of a cube infinitely far around the viewer, turned by the orientation of its pose, with an image on each of its six faces, such as a sky. |

#### The enum `Session.LayerLayout` of xr

How the image of a composition layer gives the eyes what they see.

| Value | Description |
| --- | --- |
| `mono` | Both eyes see the whole image. |
| `sideBySide` | The left eye sees the left half of the image and the right eye its right half, such as a 3D video side by side. |
| `topAndBottom` | The left eye sees the top half of the image and the right eye its bottom half, such as a 3D video top and bottom. |

#### The enum `Session.Handedness` of xr

The hand that holds a source of input.

| Value | Description |
| --- | --- |
| `none` | No hand, such as the gaze of the person or a finger on the screen of a phone. |
| `left` | The left hand. |
| `right` | The right hand. |

#### The enum `Session.TargetRayMode` of xr

Where the ray that a source of input aims with comes from.

| Value | Description |
| --- | --- |
| `gaze` | The head of the person, along the direction that it faces. |
| `trackedPointer` | A controller or a hand that the runtime tracks, along the direction that it points. |
| `screen` | A finger on the screen of a phone that shows the session, from the camera through the place it touches. |
| `transientPointer` | A pointer that exists only while the person acts with it, such as a pinch that the system aims with the eyes, whose ray starts where the system decides. |

#### The enum `Session.BlendMode` of xr

How the display of the device mixes the views with the world around the person.

| Value | Description |
| --- | --- |
| `opaque` | The views hide the world, as a headset of virtual reality shows them. |
| `additive` | The display adds the light of the views to the world, so black shows the world as it is, as a headset with clear lenses shows them. |
| `alphaBlend` | The views lie over the world with the alpha of their pixels, so a transparent pixel shows the world, as the passthrough of a headset or the camera of a phone shows it. |

#### The enum `Session.ColorFormat` of xr

The pixels of the color of the image of a view.

| Value | Description |
| --- | --- |
| `rgba8` | Four channels of 8 bits, which hold the colors of sRGB with their curve, as the engine writes them. |
| `rgba8Srgb` | Four channels of 8 bits that the GPU encodes with the curve of sRGB as it writes them. |
| `bgra8` | Four channels of 8 bits in the order blue, green, red and alpha, which hold the colors of sRGB with their curve. |
| `rgba16Float` | Four channels of half floats, which hold linear light. |

#### The enum `Session.DepthFormat` of xr

The pixels of the depth of the image of a view, which the runtime reads to reproject the frame.

| Value | Description |
| --- | --- |
| `none` | The view hands the runtime no depth. |
| `depth16` | A depth of 16 bits. |
| `depth24Stencil8` | A depth of 24 bits with a stencil of 8 bits. |
| `depth32Float` | A depth of 32-bit floats. |
| `depth32FloatStencil8` | A depth of 32-bit floats with a stencil of 8 bits. |

#### The struct `Session.Event` of xr

What happened to the session, which stays valid while the callback runs.

| Field | Type | Description |
| --- | --- | --- |
| `kind` | `enum<EventKind>` | What happened. |
| `state` | `enum<State>` | The state of the session, which `stateChanged` carries. |
| `message` | `string` | The sentence of a refusal or of a failure. |

#### The struct `Session.Pose` of xr

A place and a turn in meters.

| Field | Type | Description |
| --- | --- | --- |
| `position` | `vec3` | The place in meters. |
| `orientation` | `quat` | The turn, a normalized quaternion. |

#### The struct `Session.HitTest` of xr

A ray that the runtime casts into the world around the person in every frame from the moment that `addHitTest` took it, such as the middle of the screen of a phone where the app shows where a model lands.

| Field | Type | Description |
| --- | --- | --- |
| `space` | `enum<Space>` | The space of the origin and the direction, which the ray follows as the space moves, such as `viewer` for a ray that leaves the camera of a phone. |
| `origin` | `vec3` | Where the ray starts in its space, in meters. |
| `direction` | `vec3` | Where the ray points in its space, a vector of any length above 0. |
| `kinds` | `u32` | What the ray meets, one bit for each of the kinds `plane`, `point`, `mesh` and `depth`, 1 shifted left by the value of the kind in `HitKind`, such as 1 for planes alone. |

#### The struct `Session.Frame` of xr

The frame of the runtime that the frame of the engine draws.

| Field | Type | Description |
| --- | --- | --- |
| `displayTime` | `f64` | The seconds on the clock of the runtime when the runtime predicts that the frame shows, which every pose of the frame is predicted for. |
| `shouldRender` | `bool` | Whether the person will see the frame, which the engine then draws, while a frame that nobody sees only updates. |
| `viewCount` | `u32` | The views of the frame, one for each eye of a headset and one for a phone or an inline session. |

#### The struct `Session.View` of xr

One view of a frame, such as an eye of a headset. The views of two or more eyes alternate from the left eye, so each view at an even index belongs to the left eye and each view at an odd index to the right eye.

| Field | Type | Description |
| --- | --- | --- |
| `pose` | `struct<Pose>` | The place and the turn of the view in the space of the session, predicted for the moment the frame shows. |
| `fov` | `vec4` | The field of view in radians, from the middle to the left, right, top and bottom edges in `x`, `y`, `z` and `w`, where the left and the bottom angles are negative, so a view may look off its middle. |
| `width` | `u32` | The pixels of the width of the image of the view that the runtime recommends. |
| `height` | `u32` | The pixels of the height of the image of the view that the runtime recommends. |
| `scale` | `f32` | The share of the recommended size that the engine draws the view at, from 0 to 1, which the app lowers to keep its frames on time. |

#### The struct `Session.Target` of xr

The image that the engine draws a view of a frame into, which the runtime owns, shows and reprojects, and which stays valid until `endFrame`. Several views may share one image, each in its own viewport, such as the two eyes of the WebGL layer of a session of WebXR.

| Field | Type | Description |
| --- | --- | --- |
| `kind` | `enum<TargetKind>` | What the image is. |
| `api` | `enum<gpu.Api>` | The graphics API of the image, which is the one of the GPU device of the app. |
| `color` | `u64` | The color of the image in the graphics API: the name of a texture or a framebuffer of OpenGL, OpenGL ES or WebGL2, an `id<MTLTexture>` of Metal, a `VkImage` of Vulkan, an `ID3D11Texture2D` or an `ID3D12Resource` of Direct3D or a `WGPUTexture` of WebGPU, and 0 for the window. |
| `depth` | `u64` | The depth of the image in the same form, which the engine writes the depth of the view into for the runtime, or 0 for none. |
| `colorFormat` | `enum<ColorFormat>` | The pixels of the color. |
| `depthFormat` | `enum<DepthFormat>` | The pixels of the depth, `none` without one. |
| `width` | `i32` | The width of the image in pixels. |
| `height` | `i32` | The height of the image in pixels. |
| `layer` | `u32` | The layer of an array of textures that the view draws into, 0 for a texture without layers. |
| `layers` | `u32` | The layers of the texture, 1 for a texture without layers. |
| `viewport` | `rect` | The pixels of the image that the view covers, from its top left. |
| `foveation` | `u64` | The object of the graphics API by which the passes into the image shade fewer pixels away from where the person looks, an `id<MTLRasterizationRateMap>` of Metal whose screen size is the size of the image or the `VkImage` of the map of density of a Vulkan image, or 0 for none. |

#### The struct `Session.LayerShape` of xr

The shape and the image of a composition layer, whose fields of other kinds stay unread. A layer of a session lies in a space that the session asked for, such as the space of the session for a panel that stays in the room or `viewer` for one that follows the head.

| Field | Type | Description |
| --- | --- | --- |
| `kind` | `enum<LayerKind>` | The shape of the layer. |
| `layout` | `enum<LayerLayout>` | How the image gives the eyes what they see, `mono` for a cube. |
| `space` | `enum<Space>` | The space that the pose is in. |
| `pose` | `struct<Pose>` | The place and the turn of the layer in its space, of which a cube takes only the turn. |
| `width` | `f32` | The width of a quad in meters. |
| `height` | `f32` | The height of a quad in meters. |
| `radius` | `f32` | The radius of a cylinder in meters, or of an equirect, where 0 lays its image infinitely far. |
| `centralAngle` | `f32` | The angle in radians that the section of a cylinder spans around its axis. |
| `aspectRatio` | `f32` | The width of the section of a cylinder along its arc over its height. |
| `centralHorizontalAngle` | `f32` | The angle in radians that the section of an equirect spans around its vertical axis. |
| `upperVerticalAngle` | `f32` | The angle in radians above the horizon of the top of the section of an equirect. |
| `lowerVerticalAngle` | `f32` | The angle in radians of the bottom of the section of an equirect, negative below the horizon. |
| `pixelWidth` | `u32` | The width in pixels of the image of the layer, both halves of a stereo layout together, or of each face of a cube. |
| `pixelHeight` | `u32` | The height in pixels of the image of the layer, the same as its width for a cube. |

#### The struct `Session.Location` of xr

Where a space is in another one.

| Field | Type | Description |
| --- | --- | --- |
| `tracked` | `bool` | Whether the runtime tracks the space now, while a space that it lost keeps the pose it had last. |
| `pose` | `struct<Pose>` | The place and the turn of the space in the other one. |

#### The struct `Session.Model` of xr

A model of a controller that the runtime draws for a source of input, in a file of glTF that `getModelData` reads, whose nodes that move, such as the trigger or a button, `getModelNode` places in the frame that `beginFrame` read.

| Field | Type | Description |
| --- | --- | --- |
| `id` | `u64` | The number of the model, which stays the same while the runtime offers it and which no other model of the session takes. |
| `handedness` | `enum<Handedness>` | The hand of the source of input whose controller the model shows, or `none` for a model of no hand. |
| `location` | `struct<Location>` | Where the root of the model is in the space of the session. |
| `nodeCount` | `u32` | The nodes of the model that move, which `getModelNodeName` names and `getModelNode` places. |

#### The struct `Session.ModelNode` of xr

The state of a node of a model that moves.

| Field | Type | Description |
| --- | --- | --- |
| `visible` | `bool` | Whether the node shows, while a hidden node hides every node under it too. |
| `pose` | `struct<Pose>` | The place and the turn of the node in the space of its parent, which take the place of those of the file. |

#### The struct `Session.ActionState` of xr

The state of an action of the app that the runtime reads itself.

| Field | Type | Description |
| --- | --- | --- |
| `value` | `f32` | The value of an action of the type `button` or `axis`. |
| `vector` | `vec2` | The values of an action of the type `vector`, with x to the right and y up. |

#### The struct `Session.InputSource` of xr

The state of a source of input, such as a controller, a hand, the gaze or a finger on a screen, at the moment that the frame of `beginFrame` shows, whose buttons follow the standard mapping of XR controllers: the trigger, the squeeze, the touchpad, the thumbstick, the primary and the secondary buttons of the face and the menu button.

| Field | Type | Description |
| --- | --- | --- |
| `id` | `u64` | The number of the source, which stays the same while the source is there and which no other source of the session takes. |
| `handedness` | `enum<Handedness>` | The hand that holds the source. |
| `targetRayMode` | `enum<TargetRayMode>` | Where its ray comes from. |
| `hand` | `bool` | Whether the source is a hand that the runtime tracks with no controller in it, whose grip is the palm of the hand. |
| `aim` | `struct<Location>` | Where its ray is in the space of the session, which starts at the place of the pose and points along the negative z axis of its turn. |
| `hasGrip` | `bool` | Whether the source is held, such as a controller or a hand, so it has a grip. |
| `grip` | `struct<Location>` | Where the hand that holds the source is in the space of the session, which a model of the controller or the hand is drawn at, while a source without a grip reports the pose of its ray. |
| `trigger` | `f32` | How far the trigger is pressed, from 0 to 1, which is the primary action of the source, such as the select of a pinch, a gaze or a tap on the screen. |
| `squeeze` | `f32` | How far the squeeze, the grip button of a controller or the grab of a hand, is pressed, from 0 to 1. |
| `thumbstick` | `vec2` | The thumbstick, with x to the right and y up, from -1 to 1. |
| `touchpad` | `vec2` | The place of the thumb on the touchpad, with x to the right and y up, from -1 to 1. |
| `buttons` | `u32` | The buttons that are down, one bit each: 1 the trigger, 2 the squeeze, 4 the touchpad, 8 the thumbstick, 16 the primary button, 32 the secondary button and 64 the menu button. |
| `touches` | `u32` | The buttons that a finger touches, with the bits of `buttons`, on a source whose buttons sense a touch. |

### `haylen.xr.Tracking`

An interface. Where a runtime or an extension publishes what it tracks of a session of XR: the hands, the body and the face of a person, the planes, the meshes and the anchors of the world around them and the hits of the hit tests of the app, in the space of the session at the moment that the frame of `beginFrame` shows, and what a runtime of augmented reality sees of the world, the image of its camera, the light around the person and the depth of the room. The engine makes one for every runtime and every extension of each session, so the numbers of the planes, the meshes and the anchors of one never meet those of another, and keeps what each one published until it publishes it again, removes it or the session ends. Every call comes from the frame thread while the session begins its frame, from the runtime inside `beginFrame` or from an extension inside its `update`. The C++ layer calls it through `xr::TrackingClient` and implements it through `xr::TrackingProvider`.

In Lua: the module `haylen.xr` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `setHand(hand: struct<Hand>, joints: list<struct<Joint>>)` | Nothing | `frame` | `invalid`, `unsupported` | Publishes a hand that the runtime tracks in the frame. |
| `removeHand(handedness: enum<Session.Handedness>)` | Nothing | `frame` | None | Tells that the runtime no longer tracks a hand. |
| `setPlane(plane: struct<Plane>, polygon: list<vec2>)` | Nothing | `frame` | `invalid`, `unsupported` | Publishes a plane of the world, which the runtime found or changed. |
| `removePlane(id: u64)` | Nothing | `frame` | `notFound` | Tells that the runtime no longer tracks a plane. |
| `setMesh(mesh: struct<SceneMesh>, vertices: list<vec3>, indices: list<u32>)` | Nothing | `frame` | `invalid`, `unsupported` | Publishes a mesh of the world, which the runtime found or changed. |
| `removeMesh(id: u64)` | Nothing | `frame` | `notFound` | Tells that the runtime no longer tracks a mesh. |
| `setAnchor(anchor: struct<Anchor>)` | Nothing | `frame` | `invalid`, `unsupported` | Publishes where an anchor is in the frame. |
| `removeAnchor(id: u64)` | Nothing | `frame` | `notFound` | Tells that an anchor is gone, such as a persistent anchor that the person erased. |
| `setHits(test: u64, hits: list<struct<Hit>>)` | Nothing | `frame` | `invalid`, `notFound` | Publishes where the ray of a hit test of the app meets the world in the frame, nearest first, which the hits of the frame before give way to. |
| `setCamera(image: struct<CameraImage>, frame: struct<gpu.PlatformFrame>, timestamp: f64, released: callback<CameraReleased>)` | Nothing | `frame` | `invalid`, `unsupported` | Publishes the image of the camera of a view in a buffer of the platform, which the GPU converts into the image of the camera without a copy of its pixels on the CPU and which the view shows from the next frame of the engine on, until the image of the next frame of the camera replaces it. The callback runs once on the frame thread when the GPU read the buffer for the conversion, or at once when the engine refuses the image, so a camera that recycles its buffers takes a buffer back only then. Fails with `invalid` for a size that is not positive, and with `unsupported` for a kind of buffer or a format that the graphics API of the app does not import, with a message that names it. |
| `setCameraPixels(image: struct<CameraImage>, pixels: struct<CameraPixels>)` | Nothing | `frame` | `invalid`, `unsupported` | Publishes the image of the camera of a view in pixels, which the engine copies and the view shows from the next frame of the engine on, until another image replaces it. Fails with `invalid` for a size that is not positive, a stride shorter than a row or pixels that end before the last row. |
| `removeCamera(view: u32)` | Nothing | `frame` | `notFound` | Tells that the camera of a view shows nothing more, such as while the runtime lost its camera, so the view shows the clear color of the app behind what it draws. |
| `setLight(light: struct<Light>, harmonics: list<vec3>)` | Nothing | `frame` | `invalid`, `unsupported` | Publishes the light around the person in the frame. Fails with `invalid` for an intensity that is not a finite number of at least 0, a main direction without a length or harmonics that are neither none nor nine. |
| `removeLight()` | Nothing | `frame` | `notFound` | Tells that the runtime no longer estimates the light around the person. |
| `setDepth(depth: struct<Depth>)` | Nothing | `frame` | `invalid`, `unsupported` | Publishes the depth of the room of a view in the frame, which the engine copies. Fails with `invalid` for a size that is not positive, a stride shorter than a row or pixels that end before the last row. |
| `removeDepth(view: u32)` | Nothing | `frame` | `notFound` | Tells that the runtime no longer measures the depth of the room of a view. |
| `setBody(joints: list<struct<BodyJoint>>)` | Nothing | `frame` | `invalid`, `unsupported` | Publishes the body that the runtime tracks in the frame: the one of the person who wears the headset, or of the person whom the camera of a phone sees. |
| `removeBody()` | Nothing | `frame` | None | Tells that the runtime no longer tracks the body. |
| `setFace(face: struct<Face>, weights: list<f32>)` | Nothing | `frame` | `invalid`, `unsupported` | Publishes the face that the runtime tracks in the frame: the one of the person who wears the headset, or of the person whom the camera of a phone sees. |
| `removeFace()` | Nothing | `frame` | None | Tells that the runtime no longer tracks the face. |

#### The enum `Tracking.DepthUnit` of xr

The values of the pixels of a depth image of the world.

| Value | Description |
| --- | --- |
| `millimeters` | Whole millimeters in unsigned 16-bit numbers, as the depth of a camera often comes, where 0 is a pixel that the camera did not measure. |
| `meters` | Meters in 32-bit floats, where 0 is a pixel that the camera did not measure. |

#### The enum `Tracking.PlaneAlignment` of xr

Which way a plane of the world lies.

| Value | Description |
| --- | --- |
| `horizontal` | A plane that lies flat, such as the floor, a table or the ceiling. |
| `vertical` | A plane that stands upright, such as a wall or a door. |
| `arbitrary` | A plane at another angle, such as a ramp. |

#### The struct `Tracking.Hit` of xr

A place where the ray of a hit test meets the world.

| Field | Type | Description |
| --- | --- | --- |
| `pose` | `struct<Session.Pose>` | The point that the ray meets in the space of the session, whose y axis is the normal of the surface there and whose negative z axis points along the ray as the surface lets it. |
| `distance` | `f32` | The distance in meters along the ray from its origin to the point. |
| `kind` | `enum<Session.HitKind>` | What the ray met. |
| `plane` | `u64` | The number of the plane that the ray met, under which the same source published it with `setPlane`, or 0 for none. |

#### The struct `Tracking.CameraImage` of xr

Where the image of a camera lies in a view of a session, which a runtime of augmented reality on a phone publishes for every frame of its camera, and which the engine shows behind what the app draws in that view. A point of the viewport of the view, from 0 at its top left to 1 at its bottom right, reads the image at the texture coordinates `u.x * x + u.y * y + u.z` and `v.x * x + v.y * y + v.z`, from 0 at the top left of the image to 1 at its bottom right, which turns and crops the image of the sensor to the screen.

| Field | Type | Description |
| --- | --- | --- |
| `view` | `u32` | The view that shows the image, 0 for the one view of a phone. |
| `u` | `vec3` | The terms of the coordinate across the image. |
| `v` | `vec3` | The terms of the coordinate down the image. |

#### The struct `Tracking.CameraPixels` of xr

An image of a camera in RGBA pixels of sRGB colors, which the engine copies, for a runtime whose camera hands its images to the CPU.

| Field | Type | Description |
| --- | --- | --- |
| `pixels` | `bytes` | The pixels, four bytes each, whose rows start `stride` bytes apart. |
| `width` | `u32` | The width in pixels. |
| `height` | `u32` | The height in pixels. |
| `stride` | `u32` | The bytes from the start of one row to the start of the next, at least four times the width. |
| `timestamp` | `f64` | The time of the image in seconds, on a clock of the runtime. |

#### The struct `Tracking.CameraReleased` of xr

An image of a camera in a buffer of the platform that the engine let go of.

| Field | Type | Description |
| --- | --- | --- |
| `view` | `u32` | The view that showed the image. |
| `timestamp` | `f64` | The time of the image that the engine let go of. |

#### The struct `Tracking.Light` of xr

The light around the person that a runtime of augmented reality estimates from the images of its camera, which the engine lights the world of the session with, in the units of the lights of 3D.

| Field | Type | Description |
| --- | --- | --- |
| `ambientIntensity` | `f32` | The illuminance in lux that the light from every side gives a surface, which the harmonics take the place of where the runtime gives them. |
| `ambientColor` | `color` | The color of the light from every side in sRGB. |
| `mainIntensity` | `f32` | The illuminance in lux that the strongest light gives a surface that faces it, 0 where the runtime finds none. |
| `mainColor` | `color` | The color of the strongest light in sRGB. |
| `mainDirection` | `vec3` | Where the strongest light travels in the space of the session, a vector of length 1. |

#### The struct `Tracking.Depth` of xr

The distance from the camera of a view to the world in every pixel of an image of the depth of the room, which the engine hides what the app draws behind the world with. A point of the viewport of the view, from 0 at its top left to 1 at its bottom right, reads the image at the texture coordinates `u.x * x + u.y * y + u.z` and `v.x * x + v.y * y + v.z`, as the image of the camera does.

| Field | Type | Description |
| --- | --- | --- |
| `view` | `u32` | The view that the image measures, 0 for the one view of a phone. |
| `pixels` | `bytes` | The distances along the axis of the view, in the unit, whose rows start `stride` bytes apart. |
| `width` | `u32` | The width in pixels. |
| `height` | `u32` | The height in pixels. |
| `stride` | `u32` | The bytes from the start of one row to the start of the next, at least the bytes of a row. |
| `unit` | `enum<DepthUnit>` | The values of the pixels. |
| `u` | `vec3` | The terms of the coordinate across the image. |
| `v` | `vec3` | The terms of the coordinate down the image. |

#### The struct `Tracking.Joint` of xr

A joint of a hand.

| Field | Type | Description |
| --- | --- | --- |
| `location` | `struct<Session.Location>` | Where the joint is in the space of the session, whose negative z axis points along the bone toward the tip of the finger and whose y axis points out of the back of the hand. |
| `radius` | `f32` | The distance in meters from the joint to the skin. |

#### The struct `Tracking.Hand` of xr

A hand of the person that the runtime tracks.

| Field | Type | Description |
| --- | --- | --- |
| `handedness` | `enum<Session.Handedness>` | Which hand it is, `left` or `right`. |
| `pinch` | `f32` | How far the tips of the thumb and the index finger close on each other, from 0 to 1 when they touch. |
| `aim` | `struct<Session.Location>` | The ray that the hand points with, which starts at the place of the pose and runs along the negative z axis of its turn, untracked where the runtime aims no ray with the hand. |

#### The struct `Tracking.BodyJoint` of xr

A joint of a body.

| Field | Type | Description |
| --- | --- | --- |
| `location` | `struct<Session.Location>` | Where the joint is in the space of the session, and how it turned from the pose of a T, in which the person stands upright and looks along the negative z axis with the arms out to the sides and the palms down, so every joint of a person in that pose has no turn. |
| `confidence` | `f32` | How sure the runtime is of the joint, from 0 for a guess to 1, and 1 where it does not tell. |

#### The struct `Tracking.Face` of xr

A face that the runtime tracks.

| Field | Type | Description |
| --- | --- | --- |
| `location` | `struct<Session.Location>` | Where the middle of the head is in the space of the session, with no turn for a face that looks upright along the negative z axis, untracked where the runtime reads the expressions of the face alone. |
| `upperConfidence` | `f32` | How sure the runtime is of the eyes, the brows and the nose, from 0 to 1, and 1 where it does not tell. |
| `lowerConfidence` | `f32` | How sure the runtime is of the cheeks, the jaw, the mouth and the tongue, from 0 to 1, and 1 where it does not tell. |

#### The struct `Tracking.Plane` of xr

A flat surface of the world around the person.

| Field | Type | Description |
| --- | --- | --- |
| `id` | `u64` | The number of the plane, which stays the same while the runtime tracks it. |
| `pose` | `struct<Session.Pose>` | The middle of the plane in the space of the session, whose y axis is the normal of the plane. |
| `alignment` | `enum<PlaneAlignment>` | Which way the plane lies. |
| `label` | `string` | What the plane is in camelCase, such as `floor`, `wall`, `ceiling` or `table`, empty where the runtime does not tell it. |

#### The struct `Tracking.SceneMesh` of xr

A mesh of the surfaces of the world around the person.

| Field | Type | Description |
| --- | --- | --- |
| `id` | `u64` | The number of the mesh, which stays the same while the runtime tracks it. |
| `pose` | `struct<Session.Pose>` | Where the origin of the vertices is in the space of the session. |
| `label` | `string` | What the mesh is in camelCase, such as `wall`, `couch` or `table`, empty where the runtime does not tell it. |

#### The struct `Tracking.Anchor` of xr

A place fixed to the world, which the runtime follows as it learns more of the world.

| Field | Type | Description |
| --- | --- | --- |
| `id` | `u64` | The number of the anchor, the one that `Session.addAnchor` returned for an anchor that the app made. |
| `location` | `struct<Session.Location>` | Where the anchor is in the space of the session, untracked while the runtime does not know where it is. |
| `persistentId` | `string` | The name that the anchor keeps across sessions and devices, empty for an anchor of this session alone. |
| `label` | `string` | What the anchor marks, such as the name of an image that the runtime found, empty for an anchor that marks nothing of its own. |

### `haylen.xr.Extension`

An interface. An extension of the sessions of XR, which a plugin adds to `Extensions` for a feature that a runtime offers behind a permission or an extension of its API, such as the joints of the hands, the planes and the meshes of the world, persistent anchors, the gaze, the face or the body. Before a runtime opens a session, the engine asks every extension for the features of that runtime that it needs, and adds them to the request, so a runtime of OpenXR enables the extensions of its API and a browser asks for the features of WebXR. Once the session opened, the extension reaches the system through the handles of `Session.getNative`, reads what it tracks in every frame and publishes it through the `Tracking` that it received, which the app reads as the hands, planes, meshes and anchors of the session. The plugin owns the permission of the feature and asks for it through the permission contract before the app opens the session. The C++ layer calls it through `xr::ExtensionClient` and implements it through `xr::ExtensionProvider`.

In Lua: the module `haylen.xr` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `getName()` | `string` | `frame` | None | Returns the name of the extension, which the messages of the engine show. |
| `listFeatures(runtime: string, mode: enum<Runtime.Mode>, features: sink<Feature>)` | Nothing | `frame` | None | Writes the features that the extension needs of a runtime for a session of a mode, none where the extension does nothing on that runtime. |
| `start(session: object<Session>, tracking: object<Tracking>)` | Nothing | `frame` | `failed` | Tells that a session opened with the features that the extension asked for, which `Session.getFeature` lists where the runtime enabled them. |
| `update(session: object<Session>, frame: struct<Session.Frame>)` | Nothing | `frame` | `failed`, `unsupported` | Tells that the session began a frame, which the extension reads what it tracks for and publishes before the app updates. |
| `stop(session: object<Session>)` | Nothing | `frame` | None | Tells that the session ended, so the extension lets go of what it holds of it. |

#### The struct `Extension.Feature` of xr

A feature of a runtime that an extension needs.

| Field | Type | Description |
| --- | --- | --- |
| `name` | `string` | The camelCase name of the feature in the engine, such as `handTracking`, which each runtime turns into its own name, such as the feature `hand-tracking` of WebXR. |
| `required` | `bool` | Whether the session fails to open without it, while a feature that is not required is used where the runtime has it. |

### `haylen.xr.Runtimes`

A registry service. The runtimes of XR that the engine, the platforms and plugins add, which the engine asks for the modes of sessions, the runtime added last first. The C++ layer calls it through `xr::RuntimesClient` and implements it through `xr::RuntimesProvider`.

In Lua: the module `haylen.xr` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `add(runtime: object<Runtime>, owner: owner)` | `handle<Runtime>` | `frame` | `invalid`, `stale` | Adds a runtime under an owner, whose end removes it. |
| `remove(runtime: handle<Runtime>)` | Nothing | `frame` | `stale` | Removes a runtime, so the engine no longer asks it, while a session that it opened ends. |

### `haylen.xr.Extensions`

A registry service. The extensions of the sessions of XR that plugins add, which every session that opens after an extension was added asks for its features and tells of its frames. The C++ layer calls it through `xr::ExtensionsClient` and implements it through `xr::ExtensionsProvider`.

In Lua: the module `haylen.xr` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `add(extension: object<Extension>, owner: owner)` | `handle<Extension>` | `frame` | `invalid`, `stale` | Adds an extension under an owner, whose end removes it. |
| `remove(extension: handle<Extension>)` | Nothing | `frame` | `stale` | Removes an extension, which hears of no session anymore after it heard `stop` for every session that it started with. |

### `haylen.xr.SystemRuntime`

A singleton service. The runtime of XR of the platform, such as WebXR of a browser, which the runtime of the platform provides and the XR plugin adds to `Runtimes` after the runtime `inline` of every engine. The C++ layer calls it through `xr::SystemRuntimeClient` and implements it through `xr::SystemRuntimeProvider`.

Without a provider: This platform brings no runtime of XR, so only the runtime `inline` and the runtimes of plugins run sessions.

In Lua: the module `haylen.xr` reaches it.

| Function | Returns | Thread | Errors | Description |
| --- | --- | --- | --- | --- |
| `getRuntime()` | `object<Runtime>` | `frame` | None | Returns the runtime, which stays valid while the process runs. |

## The protocol of tool extensions

The protocol between the tooling and the tool extensions of plugins. The tooling starts the process of an extension for one task, writes it one JSON object per line on its standard input and reads one JSON object per line from its standard output, while the standard error of the process goes to the log of the command. Every object names its message in `message`. The tooling writes `start` first and `cancel` when the command stops early, and the extension writes any number of `log` and `progress` lines and ends with one `result` or one `failure`, after which its process exits.

The [guide of tool extensions](../tools/extensions.md) explains how a plugin declares and runs them.

### The messages of tool extensions

| Message | From | Description |
| --- | --- | --- |
| `start` | The tooling | The task of the extension, which the tooling writes once, first. |
| `cancel` | The tooling | Asks the extension to stop its task, after which it writes a `failure` and exits. The tooling ends a process that has not exited within the bound of its task. |
| `log` | The extension | A line for the person who runs the command, which the tooling prints as one of its own steps at its level. |
| `progress` | The extension | How much of the task is done, which the tooling shows while the task runs. |
| `result` | The extension | The end of a task that succeeded, with the result that its kind describes. |
| `failure` | The extension | The end of a task that failed, with a sentence that says what happened and what to do, which the tooling shows as the error of the command. |

#### The message `start`

| Field | Type | Required | Description |
| --- | --- | --- | --- |
| `message` | `"start"` | Yes | Always `"start"`. |
| `contract` | `integer` | Yes | The version of the plugin contract of the tooling, which names this protocol too. |
| `kind` | `string` | Yes | The kind of the task, one of the kinds of this protocol. |
| `name` | `string` | Yes | The name of the extension in the `toolExtension` contribution of its plugin. |
| `plugin` | `object` | Yes | The plugin of the extension. |
| `plugin.id` | `string` | Yes | The id of the plugin. |
| `plugin.version` | `string` | Yes | The version of the plugin. |
| `plugin.folder` | `string` | Yes | The absolute path of the folder of the plugin. |
| `app` | `object` | Yes | The app that the task works for. |
| `app.folder` | `string` | Yes | The absolute path of the folder of the app. |
| `app.name` | `string` | Yes | The name of the app. |
| `app.identifier` | `string` | Yes | The identifier of the app. |
| `target` | `string` or `null` | Yes | The target that the task builds for, such as `ios`, or null for a task of no target, such as a command. |
| `configuration` | `"debug"`, `"release"`, `null` | Yes | The configuration of the build, or null for a task of no build. |
| `parameters` | `object` | Yes | The values of the parameters of the plugin for the platform of the target, with their defaults, without its secret parameters. |
| `secrets` | `object` | Yes | The values of the secret parameters of the plugin that the environment holds, by name, which reach no other place. |
| `request` | `object` | Yes | What the kind of the task asks for, as the kind describes. |

#### The message `cancel`

| Field | Type | Required | Description |
| --- | --- | --- | --- |
| `message` | `"cancel"` | Yes | Always `"cancel"`. |

#### The message `log`

| Field | Type | Required | Description |
| --- | --- | --- | --- |
| `message` | `"log"` | Yes | Always `"log"`. |
| `level` | `"info"`, `"warning"`, `"error"` | Yes | The level of the line, which the terminal marks. |
| `text` | `string` | Yes | The sentence of the line. |

#### The message `progress`

| Field | Type | Required | Description |
| --- | --- | --- | --- |
| `message` | `"progress"` | Yes | Always `"progress"`. |
| `fraction` | `number` | Yes | The share of the task that is done, from 0 to 1. |
| `text` | `string` | No | What the task does now. |

#### The message `result`

| Field | Type | Required | Description |
| --- | --- | --- | --- |
| `message` | `"result"` | Yes | Always `"result"`. |
| `result` | `object` | Yes | The result that the kind of the task describes. |

#### The message `failure`

| Field | Type | Required | Description |
| --- | --- | --- | --- |
| `message` | `"failure"` | Yes | Always `"failure"`. |
| `text` | `string` | Yes | The sentence that says what happened and what to do. |

### The kinds of tool extensions

| Kind | Description |
| --- | --- |
| `command` | A command of the plugin, which `haylen plugin run` starts with the arguments that follow its name, in the folder of the app. |
| `importer` | Converts a file of a format that the engine does not read, which the `files` of the extension name by suffix, into assets that the engine reads. It runs for each such file of the content of the app and its plugins when the app prepares and when the file changes in a development run, and the package carries the assets in place of the file. |
| `compiler` | Compiles a source file, which the `files` of the extension name by suffix, into the files that the app loads, as an importer converts a file, so the package carries the compiled files in place of the source. |
| `assetProcessor` | Processes an asset that the package carries, which the `files` of the extension name by suffix, such as one it compresses, after the importers and compilers ran. The package carries the processed asset in place of the asset. |
| `preparationStep` | Changes the generated project of a target after the backend prepared it and before the `afterPrepare` scripts of the app run, only when the inputs of the preparation changed. |
| `buildStep` | Works on the product of a build after the backend built it and before the build verifies it. |
| `packageStep` | Works on the product of a build before `haylen app package` packages it in a format, such as one that writes the catalog of the integrity of the files of the app. |
| `packageFormat` | Packages the product of a build in a format of the plugin, which `haylen app package --format` names as it names a format of a backend. |
| `symbolProcessor` | Receives the symbols of a Release build, such as to upload them to a service of crash reports, after the build verified them. |
| `contentPublisher` | Publishes the protected release of an app that `haylen content publish` publishes, such as to a server of the plugin, after the command wrote it. |
| `signer` | Signs a package that `haylen app package` wrote in a format that the `formats` of the extension name, such as with a key that a service of the plugin keeps. |
| `report` | Reports facts of the app, such as the data that a plugin collects, its size or its licenses, which `haylen project inspect` shows as a group of its own. |

#### The kind `command`

The request:

| Field | Type | Required | Description |
| --- | --- | --- | --- |
| `command` | `string` | Yes | The name of the command, one of the `commands` of the extension. |
| `arguments` | `array` of `string` | Yes | The arguments that follow the name of the command. |

The result:

It is any object, whose fields the tooling does not read.

#### The kind `importer`

The request:

| Field | Type | Required | Description |
| --- | --- | --- | --- |
| `source` | `string` | Yes | The absolute path of the file. |
| `path` | `string` | Yes | The package path of the file, such as `content/maps/island.tmx`. |
| `output` | `string` | Yes | The folder where the extension writes the assets, which the package carries in the folder of the file. |

The result:

| Field | Type | Required | Description |
| --- | --- | --- | --- |
| `files` | `array` of `string` | Yes | The paths of the assets that the extension wrote, relative to `output`. |

#### The kind `compiler`

The kind takes the request and the result of the kind `importer`.

#### The kind `assetProcessor`

The request:

| Field | Type | Required | Description |
| --- | --- | --- | --- |
| `source` | `string` | Yes | The absolute path of the asset. |
| `path` | `string` | Yes | The package path of the asset. |
| `output` | `string` | Yes | The absolute path of the file that the extension writes with the processed asset. |

The result:

It is any object, whose fields the tooling does not read.

#### The kind `preparationStep`

The request:

| Field | Type | Required | Description |
| --- | --- | --- | --- |
| `project` | `string` | Yes | The folder of the generated project. |

The result:

It is any object, whose fields the tooling does not read.

#### The kind `buildStep`

The request:

| Field | Type | Required | Description |
| --- | --- | --- | --- |
| `product` | `string` | Yes | The path of the built product, such as the app bundle or the folder of the executable. |

The result:

It is any object, whose fields the tooling does not read.

#### The kind `packageStep`

The request:

| Field | Type | Required | Description |
| --- | --- | --- | --- |
| `product` | `string` | Yes | The path of the built product. |
| `format` | `string` | Yes | The format that the command packages, such as `installer`. |

The result:

It is any object, whose fields the tooling does not read.

#### The kind `packageFormat`

The request:

| Field | Type | Required | Description |
| --- | --- | --- | --- |
| `product` | `string` | Yes | The path of the built product. |
| `format` | `string` | Yes | The format of the plugin that the command packages. |
| `output` | `string` | Yes | The folder where the extension writes the packages. |

The result:

| Field | Type | Required | Description |
| --- | --- | --- | --- |
| `files` | `array` of `string` | Yes | The paths of the packages that the extension wrote, relative to `output`. |

#### The kind `symbolProcessor`

The request:

| Field | Type | Required | Description |
| --- | --- | --- | --- |
| `symbols` | `string` | Yes | The folder `symbols/` of the product. |

The result:

It is any object, whose fields the tooling does not read.

#### The kind `contentPublisher`

The request:

| Field | Type | Required | Description |
| --- | --- | --- | --- |
| `release` | `string` | Yes | The folder of the publication tree that the command wrote. |
| `channel` | `string` | Yes | The channel of the update, such as `stable`. |
| `profile` | `string` | Yes | The content profile of the release, such as `android`. |

The result:

It is any object, whose fields the tooling does not read.

#### The kind `signer`

The request:

| Field | Type | Required | Description |
| --- | --- | --- | --- |
| `file` | `string` | Yes | The package to sign in place. |
| `format` | `string` | Yes | The format of the package. |

The result:

It is any object, whose fields the tooling does not read.

#### The kind `report`

The request:

It is an empty object.

The result:

| Field | Type | Required | Description |
| --- | --- | --- | --- |
| `title` | `string` | Yes | The title of the group of the report. |
| `rows` | `array` of `object` | Yes | The rows of the group, in the order that the report shows them. |
| `rows[].name` | `string` | Yes | The name of the row. |
| `rows[].value` | `string` | Yes | The value of the row. |
