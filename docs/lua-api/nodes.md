# 📖 `haylen.nodes`

The module `haylen.nodes` holds what node trees of both dimensions share: the worlds that hold the trees, the descriptions that save and build nodes, prefabs, components and the registry of component types. The trees themselves come from [`haylen.nodes2d`](nodes2d.md) and [`haylen.nodes3d`](nodes3d.md), and the [3D nodes guide](../3d/nodes.md) and the [2D nodes guide](../2d/nodes.md) explain how they work.

```lua
local nodes = require('haylen.nodes')
```

## Functions

The module has these functions. Each one is described in the section of what it makes.

| Function | Returns | Section |
| --- | --- | --- |
| [`nodes.newWorld(options)`](#nodesnewworldoptions) | A new world | [World](#world) |
| [`nodes.newPrefab(description)`](#nodesnewprefabdescription) | A prefab of a description | [Prefab](#prefab) |
| [`nodes.setBuildBudget(seconds)`](#nodessetbuildbudgetseconds) | Nothing | [Prefab](#prefab) |
| [`nodes.buildBudget()`](#nodesbuildbudget) | The time that builds over frames take from each frame | [Prefab](#prefab) |
| [`nodes.addComponentType(type, options)`](#nodesaddcomponenttypetype-options) | A `Connection` that removes the type | [Component](#component) |
| [`nodes.componentTypes()`](#nodescomponenttypes) | The registered component types | [Component](#component) |

### Descriptions

A description is a table, or the JSON of a `.prefab` file, with the local state of a node, its components and its `children`. The root names the `dimension` of its nodes, `2` or `3`, and the other keys are the same for every node:

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `dimension` | integer | none | The dimension of the nodes, `2` or `3`, at the root alone. |
| `name` | string | `''` | The name that paths and `find` use. |
| `enabled` | boolean | `true` | Whether the node and its descendants are on. |
| `tags` | list of strings | none | The tags of the node. |
| `data` | object | none | The data of the node, which `node.data` returns. |
| `components` | object | none | The options of each [component](#component) by the name of its type, as `node:saveComponents` writes them. |
| `children` | list | none | The descriptions of the children, in order. A description nests up to 64 levels of nodes, with those of its prefabs. |
| `prefab` | string | none | The asset that builds the node and the nodes under it, a `.prefab` file or a model, as [prefabs inside a description](#prefabs-inside-a-description) explains. |
| `prefabOptions` | object | none | What the kind of prefab takes. A model takes `scene`, the name of a scene of its file, and a `.prefab` file takes nothing. |
| `nodes` | object | none | The changes of the nodes under the root of the prefab, by their paths. |

The local state of a node takes the keys of its dimension: the [keys of 2D nodes](nodes2d.md#descriptions-of-2d-nodes) and the [keys of 3D nodes](nodes3d.md#treeaddproperties) without `tags`, `data` and `children`, with a `Vec3` as a list of three numbers, a `Quat` as a list of four and a color in the forms of [`node:saveComponents`](#nodesavecomponents). A description names its assets by their package paths, such as the texture of a sprite, and a texture, a font or particles that code made, a [view](graphics.md#textureviewoptions) of a texture included, have no path, so a saved description leaves them out. A number without end, such as the `farPlane` of a camera that sees everything, is `math.huge` in Lua and the text `"infinity"` or `"-infinity"` in a description, since JSON has no form for it.

```json
{
    "dimension": 2,
    "name": "tank",
    "tags": ["vehicle"],
    "components": {"sprite2d": {"texture": "units/tank.png", "filter": "linear"}},
    "children": [
        {"name": "turret", "y": -8, "components": {"sprite2d": {"texture": "units/turret.png", "pivot": [0.2, 0.5]}}},
        {"name": "smoke", "x": -30, "components": {"particles2d": {"effect": "effects/smoke.particles2d"}}}
    ]
}
```

#### Prefabs inside a description

A node with the key `prefab` is an instance: the asset builds the node and everything under it, and the other keys say what this instance changes. An instance may stand anywhere, at the root of a description too, so a `.prefab` file whose root names another one is a variant of it. Prefabs hold prefabs to any depth within the 64 levels, and one description builds up to 262,144 nodes.

| Key of the instance | What it does |
| --- | --- |
| `name`, `enabled`, `tags`, `data` and the keys of the dimension | Each one replaces the value of the root of the prefab. |
| `components` | The options of a component replace those of the same names and the others stay. A component that the root lacks joins it, and a component of `false` leaves it. |
| `children` | The nodes join after the children of the prefab. |
| `nodes` | An object of changes by path. The changes of a node take the same keys as this table, besides `nodes`, and `false` takes the node away with everything under it. |

A path of `nodes` holds the names from the root of the prefab, without the name of the root, such as `turret/barrel`, and it goes on into the prefabs that the prefab holds. The part `#2` names the second child of its parent, for a child without a name, with the name of an earlier sibling, with a `/` in its name or with a name that starts with `#`. Every path names a node as the prefab describes it, so the name that an instance gives a node changes no path. A path without a node is an error.

```json
{
    "dimension": 2,
    "name": "squad",
    "children": [
        {"prefab": "units/tank.prefab", "name": "leader", "nodes": {
            "turret": {"rotation": 0.5, "components": {"sprite2d": {"filter": "nearest"}}, "children": [{"name": "flag", "y": -20}]},
            "smoke": false
        }},
        {"prefab": "units/tank.prefab", "name": "second", "x": 90}
    ]
}
```

A description of 3D nodes names a `.glb` or `.gltf` file the same way, as [models in prefabs](../3d/models.md#models-in-prefabs) shows. The prefabs that a `.prefab` file names load before it, so `assets.loadAsync` brings all of them, and a file that leads back to itself fails with the error of [`assets.load`](assets.md#errors).

#### node.prefab

The path of the asset that the node is an instance of, or `nil` for any other node, the nodes under an instance included. The property is read-only.

```lua
local assets = require('haylen.assets')
local nodes = require('haylen.nodes')
local nodes2d = require('haylen.nodes2d')

local nodesWorld = nodes.newWorld()
local tree = nodes2d.tree(nodesWorld)
local squad = tree:instantiate(assets.load('units/squad.prefab'))
print(squad.prefab, squad:find('leader').prefab, squad:find('leader/turret').prefab) -- units/squad.prefab units/tank.prefab nil
```

#### tree:load(description, options)

Builds the node of a description table and its descendants and returns it, on a tree of either dimension. The optional table `options` takes `parent`, a node of the tree, and the node goes at the root without one, and `onMissing`, a function that hears of the [nodes that a prefab lost](#nodes-that-a-prefab-lost). The assets of the components load through `haylen.assets` and its cache. A build that fails, such as on an asset that does not load, raises its error and leaves none of the subtree in the tree.

```lua
local nodes = require('haylen.nodes')
local nodes2d = require('haylen.nodes2d')

local nodesWorld = nodes.newWorld()
local tree = nodes2d.tree(nodesWorld)
local board = tree:load({dimension = 2, name = 'board', children = {{name = 'title', components = {text2d = {text = 'Scores', size = 40}}}}})
print(board:find('title').path)
```

#### tree:instantiate(prefab, options)

Builds the subtree of a [`Prefab`](#prefab) and returns its root, as `tree:load` does. The optional table `options` takes `parent`, `onMissing` and `overrides`, a table with the keys of an [instance](#prefabs-inside-a-description), which change the root of the prefab, such as its place and its name, and the nodes under it through `nodes`. Overrides that are not a table of keys raise `The overrides of a prefab must be an object of the keys of a description.`.

```lua
local assets = require('haylen.assets')
local nodes = require('haylen.nodes')
local nodes2d = require('haylen.nodes2d')

local nodesWorld = nodes.newWorld()
local tree = nodes2d.tree(nodesWorld)
local tank = assets.load('prefabs/tank.prefab')
for index = 1, 5 do
    tree:instantiate(tank, {overrides = {name = 'tank' .. index, x = index * 160, y = 300, nodes = {turret = {rotation = index * 0.2}}}})
end
```

#### tree:instantiateAsync(prefab, options)

Builds the subtree of a [`Prefab`](#prefab) over frames and returns a promise of its root, so a large prefab never holds up a frame. The prefabs, the models and the assets of the components load in the background first. Then the nodes join the tree within the [budget](#nodessetbuildbudgetseconds) of each frame, and the root stays off until the last node stands, so nothing of the subtree runs or draws before, and the `childAdded` of the parent tells of the root then. A model is one step of the build, with all of its nodes.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `parent` | node | The root of the tree | The node that the subtree goes under. |
| `overrides` | table | None | The changes of the prefab, as `tree:instantiate` takes them. |
| `onMissing` | function | None | Hears of the [nodes that a prefab lost](#nodes-that-a-prefab-lost), before the first node joins the tree. |
| `owner` | table or userdata | The [default owner](events.md#owners) | Gives the build up when the owner ends first. |
| `cancel` | `Cancellation` | None | Gives the build up when [`haylen.newCancellation`](haylen.md#haylennewcancellation) cancels it first, as the owner does. |

A build that ends early takes its nodes away without an event, so no half of a subtree stays in the tree. The promise then rejects with the code `cancelled`: with the message `The call "tree:instantiateAsync" was cancelled.` for the owner and the cancellation, and with `The world, the parent or the root of the prefab went before all of its nodes stood.` when the app destroyed one of them. A build that fails, such as on an asset that does not load, rejects with its error. The world keeps building while it is paused.

```lua
local assets = require('haylen.assets')
local async = require('async')
local nodes2d = require('haylen.nodes2d')
local scene = require('haylen.scene')

scene.push({
    enter = function(self)
        async.spawn(function()
            local town = assets.loadAsync('levels/town.prefab', nil, {owner = self}):await()
            local root = town and nodes2d.tree(scene.world(self)):instantiateAsync(town, {owner = self}):await()
            if root then
                print(root.path .. ' stands')
            end
        end)
    end,
})
```

#### Nodes that a prefab lost

A saved instance names the nodes that it changes by their paths. An update of the app may rename a node of the prefab or take it away, and a save that a player made before then changes a node that is not there. Without `onMissing` such a description raises its error. With it, the build goes on without the change, and the function hears of each one once, so nothing gets lost in silence. It receives a table:

| Field | Type | Meaning |
| --- | --- | --- |
| `prefab` | string | The file of the prefab, or an empty string for a prefab that code made. |
| `instance` | string | The path of the names of the instance in its description. |
| `path` | string | The path of the node from the root of the prefab, as the key `nodes` names it. |
| `changes` | table or `false` | The changes of the node, or `false` for a node that the instance takes away. |

The function covers the description that the app loads, the prefab that `nodes.newPrefab` made and the overrides of the call. A `.prefab` file that names a missing node keeps the error, since the app ships the file and its mistake. An error of the function shows on the error screen, and the build goes on.

```lua
local nodes = require('haylen.nodes')
local nodes2d = require('haylen.nodes2d')
local storage = require('haylen.storage')

local nodesWorld = nodes.newWorld()
local tree = nodes2d.tree(nodesWorld)
if storage.exists('saves/base.json') then
    tree:load(storage.readJson('saves/base.json'), {
        onMissing = function(missing)
            print('The save changes "' .. missing.path .. '" of "' .. missing.prefab .. '", which this version does not have.')
        end,
    })
end
```

#### node:save()

Returns the description of a node and its descendants as a table, with the `dimension` at its root. The methods `tree:load` and `nodes.newPrefab` read it back, and the `json` module of Varn writes it to a file. Values equal to their defaults are left out.

An instance of a prefab saves as the key `prefab` with what the app changed since, in the form of [prefabs inside a description](#prefabs-inside-a-description): the keys that differ, the nodes that went as `false` and the nodes that joined as `children`, so the saved level takes the later changes of the file. Clones and snapshots keep the prefab of their nodes too. A prefab that `nodes.newPrefab` made has no path, so its nodes save whole. A node of a prefab that moved to another parent leaves its instance, which saves it as gone and the other parent as a node of its own.

A node whose subtree is more than 64 levels deep raises `The description of the node "<path>" nests deeper than 64 levels.`, which names the first node too deep.

```lua
local json = require('json')
local m = require('haylen.math')
local nodes = require('haylen.nodes')
local nodes3d = require('haylen.nodes3d')

local nodesWorld = nodes.newWorld()
local tree = nodes3d.tree(nodesWorld)
local crate = tree:add({name = 'crate', position = m.vec3(0, 0.5, 0), children = {{name = 'lid'}}})
print(json.encode(crate:save()))
```

#### Errors of descriptions

Every error names the node by its path of names, written here as `<path>`, and the key at fault, written as `<key>`.

- `A description of nodes must be an object.` and `The root of a description of nodes names its "dimension", 2 or 3.`
- `The description holds 3D nodes, and the tree holds 2D nodes.`, or the other way, for a description that a tree of the other dimension builds.
- `The description of the node "<path>" must be an object.` and `The key "dimension" of the node "<path>" is for the root of a description alone.`
- `The key "<key>" of the node "<path>" is unknown to 2D nodes.`, or to 3D nodes.
- `The key "<key>" of the node "<path>" must be <kind>.` for a value of the wrong type, where `<kind>` is `a string`, `a number`, `true or false`, `an integer from -2147483648 to 2147483647`, `an integer from 0 to 4294967295`, `a color such as "#FFFFFFFF"`, `a list of three numbers`, `a list of four numbers, x, y, z and w` or `a list of strings`. A rotation of length zero raises `The key "rotation" of the node "<path>" must be a rotation with a length.`.
- `The key "components" of the node "<path>" must be an object of the options of each component by the name of its type.` and `The key "children" of the node "<path>" must be a list of descriptions.`
- `The node "<path>" holds a "<type>" component, and no component type has that name. Register it in the component types of the nodes plugin.`
- `The node "<path>" holds a "<type>" component, which does not go on 2D nodes.`, or on 3D nodes.
- `The "<type>" component of the node "<path>" has no option "<key>".`, and the sentence of the type for a value that it refuses.
- `The "<type>" component of the node "<path>" cannot be saved. The property "<key>" holds a value that is not a number.` for a component that holds the result of a sum without a value, such as `0 / 0`. The assignment of such a value raises the second sentence alone.
- `The description of the node "<path>" nests deeper than 64 levels.` for a node below 64 levels of descriptions, and `The description of the node "<path>" nests deeper than 64 levels with the nodes of its prefabs.` where the prefabs reach below them.
- `The key "prefab" of the node "<path>" must be the path of a ".prefab" file or of a model.`, `The key "prefabOptions" of the node "<path>" must be an object.` and `The key "nodes" of the node "<path>" must be an object of the changes of each node of the prefab by its path.`
- `The key "nodes" of the node "<path>" is for a node that names its "prefab".`, or the same for `prefabOptions`.
- `The changes of the node "<path>" must be an object of keys, or false to take the node away.`
- `The key "<key>" of the node "<path>" is not for the changes of a node of a prefab. Name a prefab in a child, and change the nodes of a nested prefab by their whole path.`
- `The node "<path>" changes the node "<target>" of its prefab, and the prefab has no node there. Write the path of names from the root of the prefab, without the name of the root.`
- `The node "<path>" lies among 2D nodes, and its prefab "<file>" holds 3D nodes.`, or the other way.
- `The asset "<file>" builds no nodes, so a description cannot name it in "prefab". Name a ".prefab" file or a model.`
- `The prefab "<file>" takes no "prefabOptions", and the description gives it "<key>".` and `Unknown option "<key>" in the "prefabOptions" of a model, which take the name of a "scene" of its file.`
- `The description builds more than 262144 nodes with those of its prefabs, up to the node "<path>". Split it into prefabs that the app instantiates one by one.`
- `The prefab "<file>" cannot be used. <reason>` for a mistake in the file of a prefab, with one of the sentences above as its reason.

## World

A `World`, named `haylen.World` in messages, holds the node trees of one space, a 2D tree and a 3D tree, and the parts that work on them, such as the physics world that [`physics2d.world`](physics2d.md#physics2dworldworld-options) and [`physics3d.world`](physics3d.md#physics3dworldworld-options) give it and the render world of [`graphics3d.renderWorld`](graphics3d.md#graphics3drenderworldworld). Every scene owns one, which [`scene.world`](scene.md#sceneworldscene) returns, and the [lifecycle guide](../core/lifecycle.md#the-world-of-a-scene) explains how it follows its scene. A tree of the world, which [`nodes2d.tree`](nodes2d.md#nodes2dtreeworld) and [`nodes3d.tree`](nodes3d.md#nodes3dtreeworld) return, builds its bodies in the physics world of the same world and draws its meshes through its render world, so nothing joins them by hand. Two world values compare equal with `==` when they are the same world. Every function that takes a destroyed world raises `The world is destroyed, so it holds no trees or parts anymore. Use the world of the scene that runs, or make a new one with "nodes.newWorld".`.

### nodes.newWorld(options)

Creates an empty world and returns it, for a space of its own next to the world of the scene, such as a preview, a minimap or a level that loads in the background. The table `options` is optional, and an unknown key raises `Unknown option "<key>".`.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `owner` | table or userdata | The [default owner](events.md#owners) | What the world belongs to. The world lives until its owner ends or [`world:destroy`](#worlddestroy) runs, whether or not Lua still holds it. |

Without an `owner` the world belongs to the scripts of the app and lives until the app stops, so whoever makes a world for a moment destroys it.

```lua
local nodes = require('haylen.nodes')
local nodes3d = require('haylen.nodes3d')
local scene = require('haylen.scene')

scene.push({
    enter = function(self)
        self.preview = nodes.newWorld({owner = self})
        nodes3d.tree(self.preview):add({name = 'turntable'})
    end,
})
```

### Properties

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `destroyed` | boolean | read | Whether the world was destroyed. |
| `paused` | boolean | read | Whether the world is paused, such as the world of a scene that another scene covers. The components of its trees do not run while it is paused. |

### world:destroy()

Destroys the world with its trees, their nodes and its parts, such as its physics world and its render world. A world that was destroyed already stays as it is.

### world:instantiate(prefab, options)

Builds the subtree of a [`Prefab`](#prefab) at the root of the tree of its dimension and returns its root node. The optional table `options` takes `overrides` and `onMissing`, as [`tree:instantiate`](#treeinstantiateprefab-options) does.

```lua
local assets = require('haylen.assets')
local scene = require('haylen.scene')

scene.push({
    enter = function(self)
        local tank = assets.load('prefabs/tank.prefab')
        scene.world(self):instantiate(tank, {overrides = {x = 160, y = 300}})
    end,
})
```

### world:instantiateAsync(prefab, options)

Builds the subtree of a [`Prefab`](#prefab) at the root of the tree of its dimension over frames and returns a promise of its root. The options are those of [`tree:instantiateAsync`](#treeinstantiateasyncprefab-options) without `parent`.

## Prefab

A `Prefab` is a description whose shape is checked. It comes from a `.prefab` file, which `assets.load` loads as the asset type `prefab` and checks on a worker thread, or from `nodes.newPrefab`. A build checks the keys of the dimension of its tree. In development, a saved `.prefab` file changes the prefab in place, and so does a file that it names: the next instances take the change, and the instances that stand keep their nodes. Two prefab values compare equal with `==` when they are the same prefab.

### nodes.newPrefab(description)

Creates a [`Prefab`](#prefab) from a [description](#descriptions) table and checks it at once. A description with a mistake raises an error that names the node by its path of names and the key at fault, as the [errors of descriptions](#errors-of-descriptions) list.

```lua
local nodes = require('haylen.nodes')
local nodes2d = require('haylen.nodes2d')

local marker = nodes.newPrefab({dimension = 2, name = 'marker', children = {{name = 'label', y = -24, components = {text2d = {text = 'Here', size = 20, anchor = {0.5, 1}}}}}})
local nodesWorld = nodes.newWorld()
local tree = nodes2d.tree(nodesWorld)
tree:instantiate(marker, {overrides = {x = 200, y = 100}})
```

### nodes.setBuildBudget(seconds)

Sets the time in seconds that the builds of [`tree:instantiateAsync`](#treeinstantiateasyncprefab-options) take from each frame together, `0.004` by default. At least one step runs in each frame, such as one node or a whole model, so a budget of `0` still builds. A screen that hides the game may take more time, such as `0.012` behind a loading view. A negative time raises `The build budget cannot be negative.`.

```lua
local nodes = require('haylen.nodes')

nodes.setBuildBudget(0.012)
```

### nodes.buildBudget()

Returns the time in seconds that `nodes.setBuildBudget` set.

### Properties

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `description` | table | read | The [description](#descriptions) as a table, with the prefabs that it names by their paths. |
| `dimension` | integer | read | The dimension of its nodes, `2` or `3`. |

```lua
local assets = require('haylen.assets')

local tank = assets.load('prefabs/tank.prefab')
print(tank.description.name, tank.dimension)
```

## Component

A `Component` is a handle to the component of one type that a node of either dimension holds, which `node:addComponent`, `node:component` and `node:components` return. The types come from the registry of the nodes plugin, where the engine and the plugins of the app register them, as the [3D nodes guide](../3d/nodes.md#components) explains. A node holds at most one component of each type, and at most one of each group, such as the group `drawable2d` of what a [2D node shows](../2d/nodes.md#what-a-node-shows). Two component values compare equal with `==` when they name the component of one type of the same node.

### nodes.addComponentType(type, options)

Adds a component type of Lua that the table `type` describes and returns a [`Connection`](signal.md#connection) that removes it. The values of its components live in C++ like those of every type, so `component:get`, `component:set`, saves, tweens of numbers and the inspector reach them.

A type works in one of two ways, or in both. Its [hooks](#hooks-of-a-type), such as `start`, `update` and `stop`, run for each component with a `self` of its own, which is the simple way to write what one thing does. Its function `run` is called once for each phase it names with the list of the nodes of its components that are on, the seconds of the phase and the name of the phase, which is the fast way to move thousands. Both run after the types added before it ran the phase in every tree, and `run` before the hooks.

The type leaves when its connection disconnects or its owner ends, which takes its components off every node. The table `options` takes `owner`, which is the [default owner](events.md#owners) when it is left out, so a module that reloads adds its type again.

In development, the components stay while the module that adds their type reloads. When its new code adds a type of the same name, each component keeps its place, its values and its `self`, whose methods and hooks are the new ones from the next phase on. The hook `start` does not run again, unless it failed before, and `stop` does not run. When the new code adds no type of that name, or one without a dimension that the type had, the components leave with their `stop`. When it changes the properties, the app restarts.

A type added again under the name of an earlier one takes properties of the same names and kinds, each with the same `range`, `options`, `unit`, `group`, `hint` and `asset`, with any defaults, since the type registry keeps the type of its values for the whole run of the app.

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `name` | string | none | The name that `node:addComponent` takes, of letters and digits that start with a lowercase letter, such as `'spinner'`. |
| `dimensions` | list of integers | `{2, 3}` | The dimensions whose nodes take the type, `2`, `3` or both. |
| `phases` | list of strings | `{'update'}` | The [phases](../3d/nodes.md#phases-of-components) that call `run`, which a type without `run` leaves out: `'fixedUpdate'`, `'update'`, `'lateUpdate'` and `'afterTransforms'`. |
| `properties` | table | none | Each [property](#properties-of-a-type) by its name: its default value or a table that describes it. |
| `emits` | list of strings | none | The names of the [events](#componentemitevent-value) that the components of the type tell, such as `{'pulled'}`. |
| `run` | `function(nodes, seconds, phase)` | none | Called once for each of the `phases` with the nodes of the components of the type that are on, in no fixed order. |
| `start`, `fixedUpdate`, `update`, `lateUpdate`, `afterTransforms`, `stop`, `methods`, `events` | functions and tables | none | The [hooks](#hooks-of-a-type) that each component runs. |

- A name that is not of letters and digits that start with a lowercase letter raises `A component type of Lua needs a "name" of letters and digits that starts with a lowercase letter, such as "spinner".`.
- A type without `run` and without a hook raises `The component type "<name>" needs a function to call: "run", which receives the nodes of its components once for each phase, or a hook that each component runs, such as "start" or "update".`.
- The key `phases` of a type without `run` raises `The "phases" of the component type "<name>" call its function "run", which it lacks. A hook runs in the phase that it is named after.`.
- An empty list of `dimensions` raises `The component type "<name>" needs at least one dimension.`.
- A default of another kind raises `The property "<property>" of the component type "<name>" takes a boolean, a number, a string, a vector, a quaternion or a color as its default value.`.
- A type whose properties differ from those of a type of the name added before raises `The component type "<name>" holds other properties than the type of the name that the app added before. Restart the app to change the properties of a component type.`.
- A name that another added type has raises `A component type named "<name>" is registered already.`. A type that takes the name of a type of the engine answers it, in the calls, the saves and the prefabs of the app, and the full name, such as `haylen.sprite2d`, always means the type of the engine. What a node saves writes that full name while a type of the app covers it.
- An event without a name or one named twice raises `The component type "<name>" names the event "<event>". Give every event a name of its own.`, and an unknown key raises `Unknown option "<key>".`.

```lua
local nodes = require('haylen.nodes')

nodes.addComponentType({
    name = 'blinker',
    dimensions = {2},
    properties = {period = 0.5},
    run = function(list, seconds)
        for _, node in ipairs(list) do
            local period = node:component('blinker'):get('period')
            node.visible = (os.clock() % (2 * period)) < period
        end
    end,
}, {owner = self})
```

#### Properties of a type

A property is its default value alone, whose kind is the kind of the property, or a table that also tells tools how to edit it:

| Key | Type | Meaning |
| --- | --- | --- |
| `default` | boolean, number, string, vector, quaternion or color | The value that a new component starts with, which every property has. |
| `range` | table | The values that tools offer for a number, `{min, max, step}`, such as the ends of a slider, where a `step` of `0` or no `step` takes any value between the ends. A script still sets any number. |
| `options` | list of strings | The only texts that the property takes, which tools offer as a list. Another text raises an error, in a script as in a file. |
| `asset` | boolean | Whether the text names an asset of the package, so saves keep the asset by its [id](../content/loading.md#asset-ids). |
| `unit` | string | The unit that people read next to the value, such as `'meters'`. |
| `group` | string | The group of properties that tools show it in, such as `'Motion'`. |
| `hint` | string | The sentence that tools show next to it. |

```lua
local properties = {
    speed = {default = 2, range = {min = 0, max = 10, step = 0.5}, unit = 'meters per second', group = 'Motion'},
    mood = {default = 'calm', options = {'calm', 'angry'}, hint = 'How the guard starts the scene.'},
    alert = false,
}
```

- A `range` of a property that holds no number, or one that its default lies outside of, raises `The "range" of the property "<property>" of the component type "<name>" goes from "min" to "max" around a default value that is a number.`.
- The keys `options` and `asset` of a property that holds no text raise `The property "<property>" of the component type "<name>" holds no text, and only a text takes "options" and "asset".`.
- A default that the `options` lack raises `The default value "<value>" of the property "<property>" of the component type "<name>" is none of its "options".`.

#### Hooks of a type

The hooks of a type are functions that each of its components runs on its own. A hook takes `self`, a table that the component keeps from its start to its end, so a script reads like the script of one node. One phase calls the hook of every component in one call from the engine, and [Performance of components](../3d/nodes.md#performance-of-components) tells when `run` is the better choice.

| Key | Type | Meaning |
| --- | --- | --- |
| `start` | `function(self)` | Called once, in the first phase of the type that finds the node of the component on, right before the hook of that phase. |
| `fixedUpdate`, `update`, `lateUpdate`, `afterTransforms` | `function(self, seconds)` | Called in the phase of its name, while the node of the component is on, with the seconds of the phase. |
| `stop` | `function(self)` | Called once when a component that started leaves its node: the component is removed, its node is destroyed or its type leaves. The node and its other components are still there. |
| `methods` | table of functions | The methods of `self` by their names, such as `self:hurt(2)`. |
| `events` | table of tables | The events that each component hears: tables of `function(self, ...)` by the name of the event, under `node` for the [events of the node](../3d/nodes.md#node-handles-and-events) or under the name of a component type for those of another component of the node, which [`component:on`](#componentonevent-listener-options) lists. |

The table `self` holds these fields, and a script keeps its own state in any other field:

| Field | Type | Meaning |
| --- | --- | --- |
| `node` | Node2D or Node3D | The node that holds the component. |
| `component` | Component | The component itself. |
| Each property | The kind of the property | Reads and writes the property of the component, as `component:get` and `component:set` do. A vector is a copy, so a script sets the whole vector to change it. |
| Each method | function | The function of `methods`. |

- The table `self` is an [owner](events.md#owners), so what a script registers with `{owner = self}`, such as a timer or a listener, ends after `stop`.
- The listeners of `events` connect right before `start` and end with the component.
- A component that goes in the middle of a phase runs no hook anymore, in that phase either. A component added in a phase runs from the next phase of its type.
- An error of a hook ends the phase for the components of the type after it and shows as every error of the app. A component whose `start` failed runs no hook, and its `stop` is not called.
- The state in `self` is no part of the component. A clone, a loaded node and a node that a [snapshot](snapshots.md) brings back start over with the values of their properties, so what a save or a step of rollback has to keep belongs in `properties`. A snapshot that changes which nodes hold the type starts those scripts over without a call of `stop`, and a type whose owner was collected ends its scripts without one. A scene that unloads and a world that is destroyed call it.

```lua
local nodes = require('haylen.nodes')
local m = require('haylen.math')
local nodes3d = require('haylen.nodes3d')
local scene = require('haylen.scene')
local timer = require('haylen.timer')

nodes.addComponentType({
    name = 'crate',
    dimensions = {3},
    properties = {health = {default = 3, range = {min = 1, max = 10, step = 1}}, spin = 1},
    start = function(self)
        self.angle = 0
        timer.after(30, function() self.node:destroy() end, {owner = self})
    end,
    update = function(self, seconds)
        self.angle = self.angle + self.spin * seconds
        self.node.rotation = m.fromAxisAngle(m.up(), self.angle)
    end,
    stop = function(self)
        print(self.node.name .. ' is gone.')
    end,
    methods = {
        hurt = function(self, amount)
            self.health = self.health - amount
            if self.health <= 0 then
                self.node:destroy()
            end
        end,
    },
    events = {
        body3d = {contactBegin = function(self, contact) self:hurt(1) end},
    },
}, {owner = self})

local tree = nodes3d.tree(scene.world(self))
local crate = tree:add({name = 'crate', components = {body3d = {shape = 'box'}, crate = {health = 5}}})
```

- A hook that is no function raises `The "<field>" of the component type "<name>" must be a function.`, and `methods` or `events` that is no table raises `The "<field>" of the component type "<name>" must be a table.`.
- A value in `methods` that is no function under a name raises `The "<field>" of the component type "<name>" are functions by their names.`, and so does one in a table of `events`. A value of `events` that is no table under a name raises `The "events" of the component type "<name>" are tables of functions by the names of component types, or "node" for the node.`.
- A method named `node` or `component` raises `The method "<method>" of the component type "<name>" takes the name of a field of "self". Give it another name.`, and a property with one of those names or the name of a method raises `The property "<property>" of the component type "<name>" takes the name of a field or a method of "self". Give it another name.`.
- A component that starts on a node without a component that its `events` name fails with `The component "<name>" of the node "<path>" hears the events of a "<source>" component, which the node lacks. Add it before the "<name>" component starts.`.

### nodes.componentTypes()

Returns a list of the registered [component types](#component), those of the engine, of plugins and of scripts, each a table with `name`, `dimensions`, a list of the dimensions whose nodes take it, `2` and `3`, `phases`, a list of `'fixedUpdate'`, `'update'`, `'lateUpdate'` and `'afterTransforms'`, which is empty for a type whose components run in no phase, such as `'camera3d'`, `emits`, a list of the names of the [events](#componentonevent-listener-options) that its components tell, which is empty for `'behavior3d'`, since the graph of each component names its own, and `properties`, a list of tables with the `name`, the `kind`, the `unit` and `saved` of each property. The `kind` is the kind of its value in the type registry, such as `'boolean'`, `'integer'`, `'number'`, `'string'`, `'vec2'`, `'vec3'`, `'quat'` or `'list'`, the `unit` is the unit of a number, such as `'meters'`, or an empty string, and `saved` is `true` for a property that the options of `node:addComponent` take and `node:saveComponents` writes.

```lua
local nodes = require('haylen.nodes')

for _, type in ipairs(nodes.componentTypes()) do
    print(type.name, #type.properties)
end
```

### Properties

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `type` | string | read | The name of the type. |
| `node` | Node2D or Node3D | read | The node that holds the component. |
| `instance` | table or `nil` | read | The `self` of the [hooks](#hooks-of-a-type) of the component, whose methods and state other scripts reach through it. It is `nil` before the component starts and for a type without hooks. |
| `valid` | boolean | read | Whether the node still holds a component of the type. |

### node:addComponent(type, options)

Adds a component of the registered type named `type` to a node, from the optional table `options` of its properties, and returns its [`Component`](#component). A vector, a quaternion or a color passes as itself.

- A type that no plugin registered raises `No component type is named "<type>". Register it in the component types of the nodes plugin.`.
- A type of the other dimension raises `The "<type>" component does not go on 2D nodes.`, or on 3D nodes.
- A node that holds a component of the type raises `The node "<path>" holds a "<type>" component already.`, and a node that holds a component of its group raises `The node "<path>" holds a "<other>" component, and a node holds one component of the group "<group>".`.
- A property that the type lacks or a value of the wrong kind raises the sentence of the type.

### node:component(type)

Returns the [`Component`](#component) of the type that the node holds, or `nil`.

### node:components()

Returns a list of the components of the node.

### node:removeComponent(type)

Removes the component of the type from the node, or does nothing for a node without one.

### node:saveComponents()

Returns the components of the node as a table of the properties of each component by the name of its type, where a vector is a list of numbers and a quaternion a list of four. A color is text such as `#FFFF8000`, or a list of its red, green, blue and alpha when the text cannot hold it, such as the color of a light above 1. The options of a component in a scene or a prefab take both forms.

### node:loadComponents(components)

Adds the components of a table that `node:saveComponents` returned. A type that no plugin registered raises its error before any component is added.

```lua
local nodes = require('haylen.nodes')
local nodes3d = require('haylen.nodes3d')

local nodesWorld = nodes.newWorld()
local tree = nodes3d.tree(nodesWorld)
local lamp = tree:add({name = 'lamp'})
for _, component in ipairs(lamp:components()) do
    print(component.type)
end
local saved = lamp:saveComponents()
tree:add({name = 'copy'}):loadComponents(saved)
```

### component:get(name)

Returns the value of the property `name`, a vector, a quaternion or a color for a property of those kinds. A property that the type lacks raises the sentence of the type, and a component that is gone raises `The node "<path>" holds no "<type>" component.`.

### component:set(name, value)

Changes the property `name`, with the errors of [`node:addComponent`](#nodeaddcomponenttype-options).

### component:save()

Returns the properties of the component as a table, as `node:saveComponents` writes them.

### component:on(event, listener, options)

Calls `listener` each time the component tells the event named `event`, and returns a [`Connection`](signal.md#connection) that ends it. It works alike for the types of the engine, of plugins and of scripts. The table `options` takes `owner`, which is the [default owner](events.md#owners) when it is left out, and the listener also ends when the component leaves its node.

The events of a type of the engine reach the listener with the values of the method `on` of its own object:

| Type | Events | Values |
| --- | --- | --- |
| `agent2d` | `arrive`, `link` | Those of [`navigation2d.agent`](navigation2d.md#navigation2dagentcomponent). |
| `agent3d` | `arrive`, `link` | Those of [`navigation3d.agent`](navigation3d.md#navigation3dagentcomponent). |
| `animator2d` | `event`, `complete` | Those of [`animation2d.animator`](animation2d.md#animation2danimatorcomponent). |
| `animator3d` | `event`, `complete` | Those of [`animation3d.animator`](animation3d.md#animation3danimatorcomponent). |
| `behavior3d` | The events of its graph by their ids | Those of [`graphics3d.behavior`](graphics3d.md#graphics3dbehaviorcomponent). |
| `body2d` | `contactBegin`, `contactEnd`, `hit`, `sensorBegin`, `sensorEnd` | Those of [`physics2d.bodyEvents`](physics2d.md#physics2dbodyeventscomponent). |
| `body3d` | `contactBegin`, `contactEnd`, `hit`, `sensorBegin`, `sensorEnd` | Those of [`physics3d.bodyEvents`](physics3d.md#physics3dbodyeventscomponent). |
| `pathFollower3d` | `complete`, `loop` | Those of [`nodes3d.pathFollower`](nodes3d.md#nodes3dpathfollowercomponent). |
| `pointer2d` | `enter`, `move`, `leave`, `press`, `release`, `click`, `longPress`, `dragStart`, `drag`, `dragEnd`, `pinchStart`, `pinch`, `pinchEnd` | Those of [`graphics2d.pointer`](graphics2d.md#graphics2dpointercomponent). |
| `pointer3d` | `enter`, `move`, `leave`, `press`, `release`, `click`, `longPress`, `dragStart`, `drag`, `dragEnd`, `pinchStart`, `pinch`, `pinchEnd` | Those of [`graphics3d.pointer`](graphics3d.md#graphics3dpointercomponent). |
| `visibility3d` | `enter`, `exit` | None, as [`graphics3d.visibility`](graphics3d.md#graphics3dvisibilitycomponent) tells. |

The events of a type of a script or of a plugin are those that the type names, and the listener receives the one value that the event tells, a table of its fields, or `nil`.

```lua
local nodes3d = require('haylen.nodes3d')
local scene = require('haylen.scene')

local door = nodes3d.tree(scene.world(self)):add({name = 'door', components = {body3d = {shape = 'box'}}})
door:component('body3d'):on('contactBegin', function(contact)
    -- A body that the app added to the world itself has no node.
    print((contact.node and contact.node.name or 'A body') .. ' touched the door.')
end, {owner = self})
```

- An event that a type of the engine does not tell raises the sentence of its object. An event that any other type does not tell raises `The "<type>" component has no event "<event>". Listen to one of <events>.`, and one of a type without events raises `The "<type>" component has no event "<event>", since its type names no events.`.

### component:emit(event, value)

Tells the listeners of the component the event named `event`, which the `emits` of its type names, with the optional `value`: a boolean, a number, a string, a vector, a quaternion, a color or a table of them, by names or in a list. The listeners of scripts, of C++ and of plugins of every language hear it before the call returns, or, for an event that a hook of a phase tells, such as `update`, once the components of the type ran in every tree, since a listener may change the trees. A table holds no node, since the value may leave the script, so a node goes in it by its `key`.

```lua
local nodes = require('haylen.nodes')

nodes.addComponentType({
    name = 'lever',
    emits = {'pulled'},
    properties = {force = 0},
    methods = {
        pull = function(self, force)
            self.force = force
            self.component:emit('pulled', {force = force})
        end,
    },
}, {owner = self})

nodes.addComponentType({
    name = 'gate',
    events = {lever = {pulled = function(self, event) self.node.enabled = event.force < 1 end}},
}, {owner = self})
```

- A type of the engine or of a plugin tells its events by itself, so the call raises `The component type "<type>" tells its events by itself. Call "emit" on a component of a type that "nodes.addComponentType" added.`.
- An event that `emits` does not name raises the sentences of [`component:on`](#componentonevent-listener-options).

### component:remove()

Takes the component off its node.

## Errors

| Message | Cause |
| --- | --- |
| `The overrides of a prefab must be an object of the keys of a description.` | Raised by `tree:instantiate` and `world:instantiate`, as their sections explain. |
| `The world, the parent or the root of the prefab went before all of its nodes stood.` | The rejection of `tree:instantiateAsync` and `world:instantiateAsync` with the code `cancelled`, as their sections explain. |
| `The build budget cannot be negative.` | Raised by `nodes.setBuildBudget`, as its section explains. |
| `The world is destroyed, so it holds no trees or parts anymore. Use the world of the scene that runs, or make a new one with "nodes.newWorld".` | Raised by [World](#world), as its section explains. |
| `Unknown option "<key>".` | Raised by `nodes.newWorld`, as its section explains. |
| `The description of the node "<path>" nests deeper than 64 levels.` | Raised by `node:save`, as its section explains. |
| `The key "rotation" of the node "<path>" must be a rotation with a length.` | Raised by [Errors of descriptions](#errors-of-descriptions), as its section explains. |
| `A component type of Lua needs a "name" of letters and digits that starts with a lowercase letter, such as "spinner".` | Raised by `nodes.addComponentType`, as its section explains. |
| `The component type "<name>" needs a function to call: "run", which receives the nodes of its components once for each phase, or a hook that each component runs, such as "start" or "update".` | Raised by `nodes.addComponentType`, as its section explains. |
| `The "phases" of the component type "<name>" call its function "run", which it lacks. A hook runs in the phase that it is named after.` | Raised by `nodes.addComponentType`, as its section explains. |
| `The component type "<name>" needs at least one dimension.` | Raised by `nodes.addComponentType`, as its section explains. |
| `The "<field>" of the component type "<name>" must be a function.` | Raised by [Hooks of a type](#hooks-of-a-type), as its section explains. |
| `The "<field>" of the component type "<name>" must be a table.` | Raised by [Hooks of a type](#hooks-of-a-type), as its section explains. |
| `The "<field>" of the component type "<name>" are functions by their names.` | Raised by [Hooks of a type](#hooks-of-a-type), as its section explains. |
| `The "events" of the component type "<name>" are tables of functions by the names of component types, or "node" for the node.` | Raised by [Hooks of a type](#hooks-of-a-type), as its section explains. |
| `The method "<method>" of the component type "<name>" takes the name of a field of "self". Give it another name.` | Raised by [Hooks of a type](#hooks-of-a-type), as its section explains. |
| `The property "<property>" of the component type "<name>" takes the name of a field or a method of "self". Give it another name.` | Raised by [Hooks of a type](#hooks-of-a-type), as its section explains. |
| `The component "<name>" of the node "<path>" hears the events of a "<source>" component, which the node lacks. Add it before the "<name>" component starts.` | Raised by [Hooks of a type](#hooks-of-a-type), as its section explains. |
| `The property "<property>" of the component type "<name>" takes a boolean, a number, a string, a vector, a quaternion or a color as its default value.` | Raised by `nodes.addComponentType`, as its section explains. |
| `The "range" of the property "<property>" of the component type "<name>" goes from "min" to "max" around a default value that is a number.` | Raised by [Properties of a type](#properties-of-a-type), as its section explains. |
| `The property "<property>" of the component type "<name>" holds no text, and only a text takes "options" and "asset".` | Raised by [Properties of a type](#properties-of-a-type), as its section explains. |
| `The default value "<value>" of the property "<property>" of the component type "<name>" is none of its "options".` | Raised by [Properties of a type](#properties-of-a-type), as its section explains. |
| `The component type "<name>" holds other properties than the type of the name that the app added before. Restart the app to change the properties of a component type.` | Raised by `nodes.addComponentType`, as its section explains. |
| `A component type named "<name>" is registered already.` | Raised by `nodes.addComponentType`, as its section explains. |
| `Unknown option "<key>".` | Raised by `nodes.addComponentType`, as its section explains. |
| `No component type is named "<type>". Register it in the component types of the nodes plugin.` | Raised by `node:addComponent`, as its section explains. |
| `The "<type>" component does not go on 2D nodes.` | Raised by `node:addComponent`, as its section explains. |
| `The node "<path>" holds a "<type>" component already.` | Raised by `node:addComponent`, as its section explains. |
| `The node "<path>" holds a "<other>" component, and a node holds one component of the group "<group>".` | Raised by `node:addComponent`, as its section explains. |
| `The node "<path>" holds no "<type>" component.` | Raised by `component:get`, as its section explains. |
| `The component type "<name>" names the event "<event>". Give every event a name of its own.` | Raised by `nodes.addComponentType`, as its section explains. |
| `The "<type>" component has no event "<event>". Listen to one of <events>.` | Raised by `component:on` and `component:emit`, as their sections explain. |
| `The "<type>" component has no event "<event>", since its type names no events.` | Raised by `component:on` and `component:emit`, as their sections explain. |
| `The component type "<type>" tells its events by itself. Call "emit" on a component of a type that "nodes.addComponentType" added.` | Raised by `component:emit`, as its section explains. |
| `The options of a component are a table of its properties by name.` | Raised by `node:addComponent` for options with a key that is not a name. |
| `The "dimensions" of the component type "<name>" are 2, 3 or both.` | Raised by `nodes.addComponentType` for another number. |
| `The data of the node "<path>" is a single value, so Lua reads it as a table only when it is a JSON object or array.` | Raised by `node.data` of a node whose data came from C++ or a file as a number, a text or a boolean. |
