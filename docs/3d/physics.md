# 🪨 3D physics

This guide explains how 3D physics works in Haylen: what a world is, how it steps, how it uses threads and memory, what its limits do, how a world shows that two runs match, which shapes bodies collide with, how bodies, characters, vehicles, soft bodies and ragdolls move, what a world reports about contacts, sensors and sleep, how the app finds bodies with rays and shapes, how bodies draw smoothly, how to solve the common problems of 3D physics, and how a plugin puts another physics engine behind the same API. The [reference of `haylen.physics3d`](../lua-api/physics3d.md) lists every function, option and property.

## Five crates that fall

This `source/main.lua` is a whole app. Five crates fall on the ground, push each other and come to rest:

```lua
local graphics3d = require('haylen.graphics3d')
local lighting3d = require('haylen.lighting3d')
local m = require('haylen.math')
local nodes3d = require('haylen.nodes3d')
local physics3d = require('haylen.physics3d')
local scene = require('haylen.scene')

local Yard = {}

-- Adds a node that shows a box and collides as one.
function Yard:addBox(name, body, position, color)
    local node = nodes3d.tree(scene.world(self)):add({name = name, position = position})
    local mesh = graphics3d.newMesh(graphics3d.primitives.box({size = body.size}))
    graphics3d.setMesh(node:addComponent('mesh3d'), mesh, {graphics3d.newMaterial({baseColor = color})})
    node:addComponent('body3d', body)
    return node
end

function Yard:load()
    self.physics = physics3d.world(scene.world(self), {interpolate = true})
    self:addBox('ground', {type = 'static', shape = 'box', size = m.vec3(20, 1, 20)}, m.vec3(0, -0.5, 0), '#6FA352')
    for index = 1, 5 do
        self:addBox('crate' .. index, {type = 'dynamic', shape = 'box', size = m.vec3(1, 1, 1)}, m.vec3(index * 0.2, index * 1.5, 0), '#D8432F')
    end

    self.view = graphics3d.renderWorld(scene.world(self))
    self.view.environment = lighting3d.newEnvironment({sky = 'atmosphere'})
    self.view:addLight({type = 'directional', intensity = 10, direction = m.vec3(0.3, -0.6, -0.7), castsShadows = true})
    self.camera = graphics3d.newCamera({position = m.vec3(0, 4, 12), target = m.vec3(0, 1, 0), clear = 'environment'})
end

function Yard:fixedUpdate(seconds)
    self.physics:step(seconds)
end

function Yard:render()
    graphics3d.render(self.view, self.camera)
end

scene.push(Yard)
```

- Each [3D node](nodes.md) has a component `mesh3d`, which shows it, and a component `body3d`, which gives it a [body](#bodies-made-of-nodes). The physics moves the body, and the node follows it.
- The ground is `static`, so it never moves. The crates are `dynamic`, so they fall and push each other.
- The hook `fixedUpdate` steps the [world](#worlds) at a fixed rate, and `interpolate` keeps the crates [smooth](#smooth-drawing-between-fixed-steps) on a display with another rate.

Make the app with `haylen app new <folder> --dimension 3d`, as the [first scene](README.md#a-first-scene) says, since a new app leaves 3D out without it.

## Worlds

A world is one 3D simulation. It holds bodies and moves them each time the app steps it. Everything in a world is in meters, seconds and kilograms, with `y` up, as the [units of 3D](coordinates.md#units) list, so a box one unit wide is one meter wide and falls as a real box of that size falls. The default gravity pulls down with the standard gravity of the Earth, `m.standardGravity`.

```lua
local physics3d = require('haylen.physics3d')
local scene = require('haylen.scene')

scene.push({
    load = function(self)
        self.world = physics3d.world(scene.world(self))
    end,
    fixedUpdate = function(self, seconds)
        self.world:step(seconds)
    end,
})
```

The shorter examples below call this physics world `world`.

A physics world belongs to a [world of nodes](../lua-api/nodes.md#world), such as the one that every scene owns, and [`physics3d.world`](../lua-api/physics3d.md#physics3dworldworld-options) makes it the first time it is asked for and returns the same one afterward. It ends with its world of nodes, so a physics world never outlives the scene it belongs to. The method `world:destroy` ends it earlier. Once a world ends, every call on it raises an error, so code that keeps a world it should not keep fails at once instead of stepping a world that is gone. Its bodies, joints, characters, vehicles, soft bodies and ragdolls end with it, so their `valid` turns `false`, and removing one of them afterward does nothing.

An app makes as many worlds as it needs, such as the world of the level and the world of a preview of an object that turns in a menu, which [`nodes.newWorld`](../lua-api/nodes.md#nodesnewworldoptions) gives its own world of nodes. Worlds never touch each other.

## Settings

The section `physics3d` of `haylen.json` gives the settings that every world of the app starts from, and the options of `physics3d.world` change any of them for one world. The engine reads the section before any Lua runs, and a key it does not know or a value out of its range stops the app with a sentence that names the key, such as `physics3d.velocitySteps`.

```json
{
    "name": "Moon Base",
    "physics3d": {
        "gravity": [0, -1.62, 0],
        "velocitySteps": 12,
        "maxBodies": 4096
    }
}
```

The list `categories` of the section names the collision categories of the app, as the section [Who collides with whom](#who-collides-with-whom) explains.

Most settings change while the world lives, such as the gravity, the solver passes and sleeping. The limits stay for the life of the world, since the world reserves their memory when it is made: `maxBodies`, `maxBodyPairs`, `maxContactConstraints` and `threads`.

## Steps

A step advances the world by the time it receives. Step a world in the `fixedUpdate` of a scene, which runs at the fixed rate of `haylen.json`, so every step lasts the same time whatever the frame rate, and the simulation behaves the same on a slow phone and on a fast desktop.

Each step solves in passes. The velocity passes, `velocitySteps`, make bodies push each other with the right impulses, and the position passes, `positionSteps`, move overlapping bodies apart. A step can also split into `collisionSteps` equal parts, each of which finds the collisions again. A game that steps at 30 hertz with fast bodies keeps the accuracy of 60 hertz with two collision steps.

```lua
local racing = physics3d.world(scene.world(self), {collisionSteps = 2, velocitySteps = 12})
```

Contacts start a little before bodies touch, within `speculativeContactDistance`, so a fast body stops at the surface instead of sinking into it. The solver, the part of a step that works out how the bodies push each other, leaves `penetrationSlop` of overlap between resting bodies, so a pile does not jitter, and a body bounces only when it hits faster than `restitutionThreshold`, so a box set down gently stays down.

## Sleeping

A body that rests for `timeBeforeSleep` seconds, with every point slower than `sleepVelocity`, falls asleep. A sleeping body costs nothing in a step until something touches it, moves it or changes the world around it, such as a shelf that goes, moves away, turns into a sensor, takes another shape or another friction, or stops meeting the crate that sleeps on it. Leave sleeping on in almost every world, since a level full of resting objects then steps as fast as an empty one. An app that redraws only on change keeps drawing while a world has awake bodies, and stops once they all sleep.

## Threads

A world steps on the job system of the engine, which runs on the worker threads of Varn. The thread that steps the world takes part too, and runs every job that no worker started yet, so a step never waits behind other work that the workers run, such as an image that decodes. Waking the workers costs more than a small world saves, so a world steps on its `threads` only while a thousand bodies or more are awake, and on the thread that steps it otherwise. A page in the browser has no worker, so its worlds step on the thread of the frames.

Every `collisionSteps` of a step needs jobs of its own, more of them for each thread, and one step holds a bounded number of jobs. So a world with many collision steps runs on fewer threads than it asks for: at most 7 with 16 collision steps, 3 with 32 and 1 with 64, and never more than 32. The field `stepThreads` of `world:stats()` tells how many the last step took. The result of the step stays the same.

Lua never runs on a worker. A step finishes before `world:step` returns, so everything a script reads after it is the state of the finished step.

## Memory

A world reserves its memory when it is made, and a step allocates nothing, whether its bodies rest or move. The broad phase, which finds the pairs of bodies whose bounds touch, rebuilds its trees as bodies move in memory that the world reserves for `maxBodies` bodies, and the data of one step lives in the temporary memory of the world, which every step reuses. The world sizes it from its limits when it is made, mostly from `maxContactConstraints`, since a step lays out room for every contact it may solve, so a world with room for many contacts holds more of it. Joints and soft bodies add to what a step needs, so a step that needs more than the temporary memory holds still runs on memory it allocates for the rest, and the temporary memory then grows to at least what that step needed, so the steps after it allocate nothing again. The stats of the world show the size in `temporaryMemory` and the most that a step needed in `temporaryMemoryPeak`.

## Limits

The limits of a world keep its memory bounded. A step that finds more pairs of touching bodies than `maxBodyPairs`, or more contacts than `maxContactConstraints`, leaves the rest out, so some bodies may sink into each other in that step. The engine writes once in the log which limit the world ran into and where to raise it. Raise the limits of a world that holds many bodies close together, such as a pile of thousands of crates.

## Moving the origin

A float holds about seven digits, so a world loses precision far from its origin: a kilometer away, a position keeps about a tenth of a millimeter, and ten kilometers away bodies start to jitter and contacts lose their grip. An open world keeps its bodies near the origin by moving the origin along with the player. The physics world of a world of nodes stands at the origin of its tree of 3D nodes and moves with it, so the app calls [`tree:followOrigin`](../lua-api/nodes3d.md#treefolloworiginnode-options) once, or [`tree:shiftOrigin`](../lua-api/nodes3d.md#treeshiftoriginoffset) when it suits the game:

```lua
tree:followOrigin(player, {distance = 1000})
```

The shift moves every body, soft body, character and joint without waking them or changing their velocities, the transforms that interpolation blends, the last hits of rays and shape casts, the rays that a batch still casts, the contacts of the last step, the places of force fields, the targets of grabbers and what the senses remember. It happens between two steps, never inside one. A state that `world:save` made knows the origin that it stood at, so a game with rollback goes back over a shift. The [world cells guide](world-cells.md#worlds-of-many-kilometers) shows the whole recipe of a large world, with what the app moves itself.

## Determinism

A world gives the same result to the bit for the same input on every platform, whatever threads its steps run on: Windows, macOS, Linux, iOS and the other Apple platforms, Android and the web, on x64 and on arm64 alike. The method `world:stateHash` hashes the whole state of the world, every body, contact and constraint, bit for bit, so two runs compare one number. A replay checks that it plays back the game it recorded, and the players of a game with rollback or lockstep over the network send each other their inputs alone and check with the hash that they stay in step, a desktop and a phone together.

```lua
local hash = world:stateHash()
```

Three things keep the result the same everywhere. Jolt Physics builds in its cross-platform deterministic mode, which replaces the math of the C library with its own. Every part of the engine and of the apps compiles without fusing a multiplication and an addition into one rounding, which Clang and GCC would otherwise do on arm64. And the engine code that feeds the steps, such as waves, boats, vehicles, characters and senses, computes its sines, cosines and exponentials with `m.sin`, `m.cos` and `m.exp` of [`haylen.math`](../lua-api/math.md), which give the same bits on every platform. A test of the engine steps one scene of stacks, joints, a car and a boat on waves and checks one hash on every platform that continuous integration runs.

The result is the same when the inputs are the same, so a game builds its worlds in the same order on every device and computes what it feeds them with the math of the engine. The functions `math.sin`, `math.cos`, `math.exp` and the other functions of the standard `math` library of Lua come from the C library of each platform and can differ in their last bit, so a value that reaches a world, such as the direction of a push, comes from `m.sin` and `m.cos` instead, and the quaternions of `m.quat` built from an axis and an angle or from Euler angles already do.

The deterministic mode costs a little speed. The [physics benchmark](../tools/benchmarks.md) steps a 3D pile of 4000 falling boxes in 4.66 milliseconds on one thread, against 4.41 milliseconds without the mode, about 6 percent more, and in 2.45 milliseconds on four threads, against 2.39 milliseconds, on an x64 machine of the cloud.

## Saving and restoring the state

The method `world:save` saves the whole state of a world into a `WorldState3D`, and `world:restore` takes the world back to it. The steps after a restore run exactly as they ran after the save, with the same state hash. This is what network rollback needs: a game keeps the state of each recent frame, and when the input of another player arrives late, it restores the frame of that input and steps again to the present. Replays start from a saved state and step the recorded inputs again, and tests start from the same state every time. A state is a snapshot for rollback, exact to the bit, that lives in the memory of the app while it runs. It is no save file and no network message, so the app never writes it to a file or sends it. The players of a rollback game send each other their inputs instead, and they compare `world:stateHash()`, a plain number, to find out when their worlds went apart.

```lua
local history = {}

local function stepFrame(frame)
    history[frame % 8] = world:save(history[frame % 8])
    world:step(1 / 60)
end

local function rollBack(frame, present)
    world:restore(history[frame % 8])
    for again = frame, present - 1 do
        world:step(1 / 60)
    end
end
```

A state holds everything that the steps of the world read. So a game goes back over whatever happened since the save, such as a player who crouched, a crate that caught fire and lost its weight or a door that locked:

- Every body and soft body with its place, its velocities, its sleep and every setting, such as its type, its shape, its mass, its friction, its filter and its pinned vertices.
- Every joint with its settings, its motors and its targets, and the contacts between the bodies.
- The settings, the contact rules and the origin of the world.
- Every helper with its settings and what it keeps: characters with their shape, their ground and their velocity, vehicles and boats with their input, articulations with their trees, ragdolls with their motors, chains, grabbers with the body they hold, and force fields with the time of their waves.

A state shares the shapes of the bodies, which never change once they are made, instead of copying them, so a level with large meshes saves as fast as one of boxes. A mutable compound whose children change gets a new shape at each change, so a state keeps the children that the body had. Saving into a state that the app passes again reuses its memory, so a rollback that saves every step allocates nothing once its states are made.

A world takes back only a state of a world that holds the same bodies, joints and helpers, made in the same order: its own state, or that of another world that the app builds the same way. A world that added or removed one since the save, such as a joint that broke, refuses the state with a sentence that says so and stays as it was. A game that rolls back therefore keeps the bodies that it will need, and turns them off and on with `body.enabled`. What [senses](#senses-of-agents) remember, what contact listeners decide by and what the step hooks of the app keep belong to the app, which keeps them next to the state.

A network model, a replay or a tool that saves the whole simulation at every step adds the world to the [snapshots](../lua-api/snapshots.md) as a part, which saves and restores it by the number of each step and reuses the states of the steps it discarded, so the world rolls back with the timers and the state of the game:

```lua
local snapshots = require('haylen.snapshots')

snapshots.add('physics3d', world, {owner = self})
snapshots.save(step)
world:step(1 / 60)
```

In C++ the world joins through `core::StatePart<physics3d::PhysicsWorld3D>`, as the [network architecture guide](../network/architecture.md#the-pieces-of-a-network-model) shows for a timer scheduler.

### The portable state

A rollback snapshot keeps the bytes of the physics library as they are, so it lives only in the memory of the app. A save file, a player who joins a match that already runs and a server that corrects the worlds of its players need a state that outlives the process and crosses the network. The method `world:encode` returns that state as a string of bytes, in a format of Haylen with a version that no update of the physics library changes, and `world:decode` takes a world to it. The state holds the gravity, every body that the app added with its type, the kind of its shape, its place, its velocities, its sleep and its properties, and every joint between those bodies with its state.

A world takes a portable state only when it holds the same bodies and joints, made in the same order, such as a world that loads the same level and adds the same objects. The reader treats the bytes as hostile: it checks every byte and every value, and the bodies and joints of the world, before it changes anything, so a damaged state, a state of another version of Haylen or a state of another world leaves the world as it was and raises an error that says which one it is. A restore starts the contacts again from nothing, so the steps after it run steadily and follow the world that saved it closely, but not bit for bit as after `world:restore`.

| Need | Use |
| --- | --- |
| Roll back a few frames, replay inputs, start tests from one state | `world:save`, exact to the bit, in memory |
| Save a game to a file and load it later | `world:encode`, bytes that a file keeps |
| Send a match to a player who joins it | `world:encode`, bytes that the network carries |
| Correct the worlds of the players from a server that owns the truth | `world:encode` on the server, `world:decode` on each player |

A save file keeps the portable state next to what the game knows of its objects, and a load builds the level and the objects again before it restores the physics:

```lua
local storage = require('haylen.storage')

local function saveGame(path)
    storage.writeText(path, world:encode())
end

local function loadGame(path)
    world = buildLevel()
    world:decode(storage.readText(path))
end
```

A player who joins a match receives the objects of the match from the server, adds them in the order the server added them and then takes the physics state that came with them, through the connection of the game:

```lua
-- The server welcomes a player who joins.
local function welcome(player)
    sendTo(player, {objects = match.objects, physics = world:encode()})
end

-- The player builds the match from the welcome.
local function joinMatch(message)
    world = buildLevel()
    for _, object in ipairs(message.objects) do
        addObject(world, object)
    end
    world:decode(message.physics)
end
```

In C++, `PhysicsWorld3D::encode` writes the bytes into a `std::vector<std::byte>` and `PhysicsWorld3D::decode` reads a span of bytes, and a refusal throws `physics3d::PortableStateError3D`, whose `getProblem` tells whether the state is damaged, of another version, holds a value that no body or joint takes or belongs to another world.

```cpp
std::vector<std::byte> bytes;
world.encode(bytes);
other.decode(bytes);
```

The bodies of characters and vehicles, soft bodies and the joints that hold them stay out of the portable state, as the time of force fields and what step hooks keep do, and the app sends or saves their state itself, such as the place and velocity of each character.

## Shapes

A shape is the form that a body collides with. It is separate from what the app draws, so a detailed model of a crate collides as a plain box and costs little. A shape never changes once it is made. Many bodies share one shape, so a thousand crates hold one box, and a shape lives while a body or a compound holds it.

```lua
local crate = physics3d.newBox({1, 1, 1})
local ball = physics3d.newSphere(0.11)
```

### Choosing a shape

Simple shapes collide the fastest and the steadiest. Pick the simplest shape that fits the object.

| Shape | Suits |
| --- | --- |
| Sphere | Balls, marbles, round projectiles. |
| Box | Crates, walls, floors, buildings seen from far. |
| Capsule | Characters, which slide over steps and edges, and limbs. |
| Tapered capsule | Limbs that are thicker at one end, such as the arm of a ragdoll. |
| Cylinder and tapered cylinder | Barrels, wheels, pillars, buckets. |
| Convex hull | Rocks, bottles, the simplified form of any convex model. |
| Triangle mesh | The level, the terrain of a model, buildings that never move. |
| Heightfield | Terrain made of a grid of heights. |
| Plane | An endless floor or water level. |
| Compound | Objects made of parts, such as a chair of boxes or a car of a box and wheels. |

Round shapes stand along `y` around their middle. A body turns its shape, so a wheel is a cylinder on a body turned on its side.

### Solid shapes and surfaces

A sphere, a box, a capsule, a cylinder, a hull and a compound of them have a volume. They take a mass from their density, so a dynamic body moves them by real forces. The density is in kilograms per cubic meter, `1000` by default, the density of water. Wood is about `600`, stone about `2500` and steel about `7800`.

```lua
local stone = physics3d.newSphere(0.2, {density = 2500})
print(stone.mass) -- 83.8 kilograms
```

A triangle mesh, a heightfield and a plane are surfaces without a volume, so they have no mass, and only static and kinematic bodies take them. A dynamic object of a concave form, such as a bowl or a chair, is a compound of convex shapes.

The edges of a box, a cylinder and a hull are rounded by a small convex radius inside their size, `0.05` meters by default, or less for a thin box, such as a wall of two centimeters. The rounding makes their collisions faster and steadier and never grows the shape. A convex radius of 0 keeps the edges sharp.

### Meshes and terrain

A triangle mesh takes its positions and triangles from a `FloatBuffer`, from lists or from a [`MeshBvh3D`](../lua-api/spatial3d.md) that the app already built for its ray casts. The corners of a triangle run counter-clockwise on its front. Triangles without area are left out, so a mesh exported with a few broken triangles still works.

A model of a [glTF document](../lua-api/gltf.md) gives its shapes too: `physics3d.newMesh(document, node)` takes the triangles of the mesh of a node, and `physics3d.newConvexHull(document, node)` the hull of its positions. The shape keeps the space of the node, with the morph weights of the node applied and the size of the node in the world, so a body placed at the node lines up with what the model draws.

A shape tells how the physics holds it with `shape:geometry()`, the sizes, the convex radius it resolved to, the corners of a hull and the children of a compound, so a drawing of the shape matches what collides instead of guessing its rounded edges. The shape also gives the triangles of its surface with `shape:triangles()`, which the [reference](../lua-api/physics3d.md#shapegeometry) lists with the fields of each kind.

```lua
local graphics3d = require('haylen.graphics3d')
local physics3d = require('haylen.physics3d')

local crate = physics3d.newBox({1, 0.5, 1})
local box = crate:geometry()
local drawn = graphics3d.newMesh(graphics3d.primitives.roundedBox({size = box.size, radius = box.convexRadius}))
```

```lua
local level = gltf.read('models/level.glb')
local walls = world:addBody({type = 'static', shape = physics3d.newMesh(level, level.nodes[2])})
```

A heightfield takes a square grid of heights, with the meters between samples and the factor of the heights in its scale. It stores the heights in less memory than a mesh of the same terrain and collides faster. The holes of a heightfield are samples without collision, such as the mouth of a cave.

```lua
local terrain = physics3d.newHeightField(heights, 129, {scale = {2, 40, 2}, offset = {-128, 0, -128}})
```

A large mesh or terrain takes time to build. The functions that end in `Async` build it on the task pool and return a promise, so the frames go on while it builds.

```lua
async.spawn(function()
    local level = physics3d.newMeshAsync(positions, indices):await()
end)
```

A game that digs a crater gives the body of its ground another heightfield. Writing `ground.shape` wakes every body that rests on the ground, while [`ground:replaceShape(shape, {changed = box})`](../lua-api/physics3d.md#bodyreplaceshapeshape-options) wakes only the ones in and right around the box that changed, so the props at the other end of a large terrain sleep on. The box must hold everything that changed, or a prop that sleeps outside it stays in the air. The colliders of a [`terrain3d`](terrain.md) component do this by themselves.

### Compounds

A compound joins shapes into one, each child with its position and rotation in the space of the compound. A static compound builds its tree once and suits objects whose parts never change. A mutable compound gives each body that takes it a copy of its own, whose children the body adds, removes and moves while it lives, such as a ship that gains parts.

A scaled shape reuses one shape at another size, and an offset center of mass moves the point a body turns around without moving the shape, such as the low center of mass that keeps a car on its wheels.

```lua
local car = physics3d.newOffsetCenterOfMass(physics3d.newBox({1.8, 1.2, 4.2}), {0, -0.4, 0})
```

A shape belongs to the backend that made it, and only the worlds of that backend take it. A shape takes the selected backend unless the option `backend` names another, and a scaled shape, an offset center of mass and a compound take the backend of the shapes they hold, as the [backends](#backends) explain.

## Bodies

A body is an object of a world. It has a shape, a place, a rotation, and velocities when it moves. The method `world:addBody` makes one with the shape it collides with.

```lua
local crate = world:addBody({shape = physics3d.newBox({1, 1, 1}), position = {0, 4, 0}})
```

A body has one of three types:

- A static body never moves, such as the ground, a wall or a building. Static bodies cost almost nothing, since the world never moves or tests them against each other.
- A kinematic body moves only as the app moves it, by its velocity or by `moveTo`, and pushes what it touches without being pushed back, such as a moving platform, a lift or a door.
- A dynamic body moves by gravity, forces and contacts, such as a crate, a ball or a ragdoll. It needs a shape with a volume, which gives it its mass.

A body can change its type while it lives, such as a static door that falls off its hinges and becomes dynamic.

### How a body moves

Forces and torques act over the next step, such as an engine, wind or a magnet that pushes every step. Impulses change the velocity at once, such as a kick, a jump or an explosion. A force or an impulse at a point off the center of mass also turns the body, as a push on the corner of a box turns it.

```lua
ball:applyImpulse({0, ball.mass * 6, 0})
boat:applyForce({0, 0, -900}, boat.worldCenter + m.vec3(0, -0.5, 0))
```

A kinematic platform moves with `moveTo`, which gives it the velocity that brings it to its target after one step, so it carries what stands on it and pushes what it meets. Writing the position teleports a body instead, which suits spawning and respawning, since a teleport moves nothing out of the way.

```lua
function Scene:fixedUpdate(seconds)
    self.lift:moveTo({0, self.liftHeight, 0}, m.quat(), seconds)
    self.world:step(seconds)
end
```

The position, the rotation and the velocities of a body are native properties, so a tween animates them in C++ without a call of Lua for each frame, such as a door that swings open.

### Mass and how a body turns

A dynamic body takes its mass and inertia from its shape and density. The options `mass`, `inertia` and `centerOfMass` set them instead, and `body:resetMass` takes them from the shape again. Setting the mass alone keeps the form of the inertia and scales it, so the body turns as a body of that shape does. A low center of mass keeps a car or a boat upright.

The property `inverseInertia` gives the inverse of the inertia around the center of mass as a `Mat3` in the axes of the world as the body is turned now, with nothing on the axes that its locks hold, which a drag or a constraint of an app needs to find how a push at a point moves that point.

The option `locks` keeps axes still. A body locked on `z` and around `x` and `y` moves in the plane `x`, `y` like a 2D body, and a body locked around every axis never tips over, such as a character that only slides.

### Materials

The friction says how much a body grips what it slides on, and the restitution how much it bounces. A body that names no friction has 0.6, that of a common floor such as wood or concrete, so a crate stops soon after a push and a car holds the road in a turn, while ice has about 0.05 and rubber on concrete 1. When two bodies touch, their frictions and their restitutions combine by a rule: the average, the minimum, the product or the maximum. Of the rules of the two bodies, the later one in that order wins, so a ball of rubber with the rule `maximum` bounces on any floor, and an ice block with the rule `minimum` slides on any floor.

```lua
world:addBody({shape = ball, restitution = 0.8, restitutionCombine = 'maximum'})
world:addBody({shape = ice, friction = 0.02, frictionCombine = 'minimum'})
```

### Sensors and bodies that leave the world

A sensor detects what enters it without pushing it, such as the zone of a checkpoint or the reach of a door that opens, and reports it through the event `sensorBegin` of [`world:on`](#contacts-and-events). A sensor that is kinematic and has `collideWithStatic` also finds static and kinematic bodies, such as a trigger that finds the walls.

A body that is not enabled leaves the simulation with its state, so nothing touches it, pushes it or wakes it until it is enabled again, which suits an object in the inventory of a player that returns to the world later. The joints of that body hold nothing in the meantime and hold again once it returns.

### Compounds that change

A body that takes a mutable compound gets a copy of its own, so the bodies that take one compound change their children apart. The methods `body:addChild`, `body:removeChild` and `body:setChildTransform` change the children of the copy, and the body keeps its place in the world while its center of mass moves.

```lua
local ship = world:addBody({shape = physics3d.newCompound({{shape = hull}}, {mutable = true})})
ship:addChild(physics3d.newBox({4, 0.2, 1}), {2.5, 0, 0})
```

### Handles

A body in Lua and in C++ is a handle, which stays cheap to copy. A handle knows when its body is gone, and when its world is gone, even after a new world takes the place of the old one in the engine, so code that keeps a body it should not keep fails with a clear sentence instead of moving another body.

### Bodies in the type registry

The 3D physics plugin registers its types in the [type registry](../core/types.md) of the engine as it starts, by the names that Lua gives them: `Body3D`, `PhysicsWorld3D`, `Joint3D`, `SoftBody3D`, `CollisionShape3D`, `Character3D`, `RigidCharacter3D`, `WheeledVehicle3D`, `TrackedVehicle3D` and `Ragdoll3D`. Their properties carry their units, such as `meters` for the position of a body, `kilograms` for its mass and `newtons` for the break force of a joint, and their marks: what a save keeps, what tweens animate and what the inspector shows. So a tool reads and writes a body by the names of its properties, a tween moves it by name, and the inspector lists a body that C++ watches. A handle that is gone is no longer usable for the registry either, so nothing reads a removed body. The values that only some types of joint hold, such as `angle` or `halfConeAngle`, are not shown in the inspector, since it lists every joint alike:

<!-- example
void example(haylen::core::Engine& engine, haylen::physics3d::Body3D& door, haylen::core::LifetimeSource& lifetime)
-->
```cpp
#include "haylen/3d/physics/Body3D.hpp"
#include "haylen/core/PropertyTrack.hpp"
#include "haylen/core/PropertyTween.hpp"
#include "haylen/core/TweenManager.hpp"
#include "haylen/debug/DebugPlugin.hpp"

const haylen::core::TypeDescriptor& bodyType = engine.getTypes().get<haylen::physics3d::Body3D>();
auto tween = std::make_shared<haylen::core::PropertyTween>(1.0F);
tween->addTrack(haylen::core::PropertyTrack::forProperty(bodyType, &door, "position", lifetime.getLifetime(), haylen::core::TweenProperty::to(haylen::core::Variant::fromVec3({2.0F, 0.0F, 0.0F}))));
engine.getService<haylen::core::TweenManager>().add(tween);
engine.getService<haylen::debug::DebugPlugin>().watch("door", door, lifetime.getLifetime());
```

### Bodies made of nodes

A scene of 3D nodes gives a node a body with the `body3d` component instead of code that copies the place of every body to its model each frame. The component builds a rigid body of a box, a sphere, a capsule or a cylinder at the place of its node in the physics world of the world of the tree, which `physics3d.world(world)` gives. A dynamic body moves its node after every update of the scene. A kinematic body follows its node in the steps of the world and stands where the node stood at the end of the last frame once the steps of a frame ran, on a fast display and a slow one alike, so the app moves a platform by moving its node, and a static body stays where it was built. The property `sync` turns that around for a body that needs the other way: `body` makes the node follow the body, such as a kinematic cart that the app drives through its velocity, and `node` makes the body follow the node through its velocities, such as a dynamic crate that a hand holds and that still pushes what it meets. The engine places only the nodes of the bodies that the world reports awake, and once more the node of a body that just fell asleep, so a scene of ten thousand crates at rest costs nothing to keep in place and a frame at rest allocates nothing.

The body of a node that is off leaves the simulation, so it neither moves nor is hit. Once the node turns on again, the body stands where its node stands and starts at rest. Its joints hold nothing in the meantime, and what lay on it falls. A node under a parent that is scaled to nothing has no place to take, so it waits and goes to its body once the parent grows.

A game respawns a dynamic body by the place of its node: a place or a turn that the app gives the node teleports the body there and wakes it. The body keeps its velocities, so a respawn that starts at rest also sets them to zero. A move of the parent of the node leaves the body where it is. What the app does not write stays with the body, and the place counts before the next step of the world, so a match that rolls back writes the whole `position` of the node before it steps the world.

A change of a property builds the body again at the place of its node, and `physics3d.body(component)` hands out the body that the component built, or `nil` while it waits for a world:

```lua
local tree = nodes3d.tree(scene.world(self))
local crate = tree:add({name = 'crate', position = m.vec3(0, 3, 0), children = {{name = 'model'}}})
local component = crate:addComponent('body3d', {shape = 'box', size = m.vec3(1, 1, 1), mass = 20})

function Scene:fixedUpdate(seconds)
    world:step(seconds)
end

function Scene:update()
    local body = physics3d.body(component)
    if body and input.pressed('jump') then
        body:applyImpulse(m.vec3(0, 200, 0))
    end
end
```

A node hears what its body touches through [`physics3d.bodyEvents(component)`](../lua-api/physics3d.md#physics3dbodyeventscomponent), which hands every listener the node of the other body, so a coin that a player collects or a door that a crate opens needs no table from bodies to nodes:

```lua
physics3d.bodyEvents(coin):on('sensorBegin', function(event)
    if event.node == player then
        coin.node:destroy()
    end
end, {owner = self})
```

The way back works the same for every query. The function [`physics3d.node(body)`](../lua-api/physics3d.md#physics3dnodebody) gives the node whose `body3d` or `vehicle3d` component built a body, so a ray ends at the node that it hit, and `nil` for a body that the app added itself:

```lua
local hit = world:raycast(m.ray3d(muzzle.worldPosition, aim))
local target = hit and physics3d.node(hit.body)
if target and target:hasTag('enemy') then
    target:remove()
end
```

In C++, `Physics3DPlugin::getBodyType` names the component type, `Physics3DPlugin::findBody` finds the body of a component, `Physics3DPlugin::findNode` the node of a body and `physics3d::BodyEvents3D` hears its events.

## Joints

A joint holds two bodies together, or one body to the world, such as the hinge of a door, the axle of a wheel or the shoulder of a ragdoll. The method `world:addJoint` makes one from its type, its bodies and its points and axes in world space as the bodies stand.

```lua
local door = world:addBody({shape = physics3d.newBox({1, 2, 0.1}), position = {0.5, 1, 0}})
world:addJoint('hinge', door, nil, {point = {0, 1, 0}, lower = 0, upper = math.pi / 2})
```

| Joint | Suits |
| --- | --- |
| Fixed | Parts glued together that may break apart. |
| Point | Chains, ropes of links, a ball and socket without limits. |
| Distance | Ropes, springs, a tether that only pulls when it is taut. |
| Hinge | Doors, wheels, levers, the knee and the elbow of a ragdoll. |
| Slider | Drawers, pistons, elevators on rails. |
| Cone and swing twist | Shoulders, hips and necks of ragdolls, a lamp on a cable. |
| Six degrees of freedom | Anything else, each of its six axes free, limited or fixed. |
| Path | A cart on a track, a platform that follows a spline. |
| Gear, rack and pinion | Machines whose hinges and sliders move together. |
| Pulley | Two weights over two fixed points, a counterweight of a lift. |

A limit keeps a hinge, a slider or a twist between two values. Its spring softens the limit, so a door slows as it reaches the wall instead of stopping dead. A motor drives a joint at a speed or toward a place with at most its force or torque, such as the engine of a wheel or the servo of a robot arm. A motor of position pulls through its spring, so a soft spring moves gently and a stiff one snaps into place. A spring with a damping alone holds no place and only brakes, such as the closer of a door. A motor of any strength stops at the limits of its joint without pressing against them, so the gate of a garage rests at its end and opens again with the first step that turns its motor around.

The two bodies of a joint do not collide with each other unless `collideConnected` says so, so the parts of a ragdoll overlap at their joints without pushing apart.

A joint breaks when its force or torque in a step passes its `breakForce` or `breakTorque`. The world removes it after that step and reports the event `jointBreak` of `world:on` once for it, so a bridge that collapses or a chain that snaps runs the effects of the app at the moment it breaks.

```lua
local glue = world:addJoint('fixed', plank, beam, {point = {2, 3, 0}, breakForce = 20000})
world:on('jointBreak', function(joint, info)
    if joint == glue then
        sounds.crack:play()
    end
end, {owner = self})
```

### Joints that stretch or shake

A joint between a heavy body and a light one, such as a weight on a chain of thin links, holds poorly, since the solver moves the light body much more than the heavy one. A chain of twelve links of 0.2 kilograms that holds a weight of 20 kilograms hangs about 20 centimeters longer than its length, with gaps at every joint, a weight of 50 kilograms throws its links meters apart, and a hand that pulls the weight makes every link tremble and tear away, while more passes of the solver or more collision steps barely help under the pull. A [`Chain3D`](../lua-api/physics3d.md#chain3d), which `world:addChain` makes, solves it: a chain that hangs from a body or from the world ties each of its links and the body at its end to its start with a tether, a distance joint that lets it come no farther than its length along the chain, as the long range attachments of cloth do. A tether to the start never fights a light link against a heavy one, so the same chain hangs at its length and stays at it, without a tremble, under a pull along it. A hard pull across the chain, such as a hand that drags the weight aside, still opens its joints by one to three centimeters each, half of what they open without tethers, since a tether limits how far a link goes from the start and not how it turns. A joint of the chain that breaks takes the tethers past it with it, so the pieces of a broken chain fall apart, and the property `tethered` turns them off for a chain that should stretch on purpose.

```lua
local weight = world:addBody({shape = physics3d.newSphere(0.25), position = {0, 1.65, 0}, mass = 20})
local chain = world:addChain({from = {0, 5.5, 0}, to = {0, 1.9, 0}, links = 12, mass = 0.2, pinStart = true, endBody = weight})
```

Joints that a chain does not hold, such as the parts of a machine, hold better with the masses of joined bodies within about ten times of each other, more `velocitySteps` and `positionSteps` of the joint or a higher `priority`, and fewer, longer links. Where no joint may ever open, under any load or pull, an [articulation](#articulations) holds the bodies instead.

## Articulations

An articulation is a tree of links in reduced coordinates: its state is the place of its root and the angle, offset or rotation of each joint, and nothing else, so its joints cannot open, stretch or drift whatever the masses and loads. A chain of twelve links of 0.2 kilograms that holds a load of 20 kilograms keeps every joint closed while a hand drags the load aside with four times its weight, which the joints between separate bodies and the tethers of a chain cannot promise. It suits a heavy chain or a crane cable, a ragdoll that must never come apart, a robot arm, a bridge of planks and every machine of joints whose parts differ a lot in mass.

A [`Articulation3D`](../lua-api/physics3d.md#articulation3d), which `world:addArticulation` makes, takes a list of links from the root down. Each link has a solid shape placed in the world, a mass, and a joint to its `parent`, a link listed before it, at a `point` of the world. The root is the first link, and its joint holds it to the world, or lets it move freely with the joint `free`, such as the hips of a ragdoll.

| Joint | How the link moves against its parent | Limits |
| --- | --- | --- |
| `free` | Moves and turns as it pleases. Only the root takes it. | None. |
| `fixed` | Stays welded. | None. |
| `revolute` | Turns around the `axis`, as a hinge. | `lower` and `upper` in radians. |
| `prismatic` | Slides along the `axis`, as a piston. | `lower` and `upper` in meters. |
| `spherical` | Turns every way around the point, as a shoulder. | `swingLimit`, the cone of the `axis` in radians, and `lower` and `upper`, the twist around it. |

```lua
local links = {}
for index = 1, 12 do
    local top = 5.5 - 0.3 * (index - 1)
    links[index] = {parent = index > 1 and index - 1 or nil, joint = 'spherical', shape = physics3d.newBox({0.06, 0.3, 0.06}), position = {0, top - 0.15, 0}, mass = 0.2, point = {0, top, 0}}
end

links[13] = {parent = 12, joint = 'spherical', shape = physics3d.newSphere(0.25), position = {0, 1.65, 0}, mass = 20, point = {0, 1.9, 0}}
local chain = world:addArticulation({links = links})
chain:applyForce(13, {800, 0, 0})
```

Each step of the world solves the whole tree at once. It builds the mass matrix of the tree, which tells how every joint moves the links below it, finds what gravity, the velocities and the forces of the app do to each joint, and solves the contacts of the links and the limits of the joints in the space of the joints, in the same order of the same operations on every platform, so the state hash holds it like the rest of the world. The step splits into `substeps`, 4 by default, since light links under a heavy pull swing faster than one step of a frame can follow, and each substep solves its contacts and limits in `iterations`, 8 by default. Each joint has a `damping` that slows it and a spring of `stiffness` that pulls it toward its target, which is where the joint starts until `articulation:setJointTarget` moves it, so a ragdoll holds a pose or follows an animation and a robot arm drives its joints. The springs and the damping act on the velocities of the substep that they produce, so a stiff spring stays steady at any step.

The links are kinematic bodies of the world, which the articulation moves to where its tree puts them at the end of every step. Rays, shape casts and the nodes of a scene see them as bodies, and dynamic bodies that they meet are pushed by them. The contact events of [`world:on`](#contacts-and-events) tell of their contacts with dynamic bodies, as they do for every kinematic body, and of those with static and kinematic bodies, such as the ground under a foot, once the app sets `collideWithStatic` of the link, such as `chain:link(3).collideWithStatic = true`. The links rest on static bodies either way. The articulation finds the bodies that each link overlaps or nearly touches once in each step, with up to four points for each pair, which the contact manifold of the pair reduces to its widest corners, and solves those contacts with friction: a static body holds still, a kinematic body moves at its own velocity, and a dynamic body moves back by the impulse that it gives the link, so a crate that falls on a ragdoll presses it into the ground. Articulations that come close enough to touch solve together, in the most `substeps` and `iterations` that one of them asks for, so a ragdoll that falls on another presses it with its weight. Two articulations that hang from the same dynamic body are the exception: they solve one after the other, and each one meets the links of the other as kinematic bodies. The links of one articulation never collide with each other, and its `category`, `mask` and `group` decide which bodies they meet. A flat face that lands on the ground meets it at its corners, so a box rests still on its face as a body does.

An articulation owns its links: the app reads them with `articulation:link`, but moving, retyping, reshaping or removing one fails with a sentence, since the next step would undo it. The app moves the tree through its joints instead, with `setJointPosition` and `setJointRotation`, which place the links at once, and their velocities, and pushes its links with `applyForce` and `applyTorque` for the next step. A free root also moves where the app places it, with `setRootTransform` and the velocities `rootLinearVelocity` and `rootAngularVelocity`, as a body does, such as a ragdoll that a character leaves where it stood. An awake articulation costs its step: the mass matrix grows with the square of its degrees of freedom, three for each spherical joint and one for each revolute or prismatic joint, and its solve with their cube, so a few large trees cost much more than many small ones, and an articulation holds 64 links at most. The state of every articulation joins the saved state of its world and its state hash.

An articulation falls asleep as a body does, once every point of every link moves slower than the `sleepVelocity` of the world for its `timeBeforeSleep`, while the sleep of the world and its own `sleepEnabled` are on. Articulations that solve together fall asleep together, once all of them are still. A sleeping tree stops its links and costs only a look at the bodies around it. It wakes when an awake body that its filter meets reaches the bounds of its links, when a body that it rests on leaves or changes, when the app moves it, sets a joint target or pushes it, and when its parent wakes or the app places it elsewhere. A force or a torque with `{wake = false}` acts only while the tree is awake, as on a body, and `articulation.awake` tells and sets whether it sleeps.

The root can hang from a body of the same world, its `parent`, instead of holding to the world. The joint of the root links it to the parent where both stand at the start, and the links never collide with the parent. What the parent does depends on its type, which may change while the tree runs.

| Parent | How it carries the tree | Example |
| --- | --- | --- |
| Dynamic | The parent and the tree are solved as one in each step. The contacts of the parent and the joints that hold it join those of the links in the solve of the tree, so the weight of the tree presses the parent onto what holds it up and loads the joints that hold it in the same step. The pushes, forces, flotation and changes of velocity that the world and the app give the parent reach the whole tree. The two fall asleep together. | A crane on a boat, which floats deeper with its load, an arm on a cart that tips when the arm reaches out, or a heavy arm on a shelf that a joint holds level. |
| Kinematic | The parent carries the base of the tree with its own motion and an infinite mass, so the tree swings when the parent starts, stops or turns, and never moves the parent. | A robot arm on a platform that the app moves. |
| Static | The parent holds the base where it stands, as a root that holds to the world, and the base follows the parent when the app places it elsewhere. | An arm bolted to a wall. |

The articulations solve after every hook that runs before a step, so a push that a helper gives the parent in that step, such as the water of a buoyancy field, reaches the tree in the same step. The joints of a dynamic parent hold it inside the solve of the tree, with the mass of the whole tree: every lock, limit, spring, motor and friction of every type of joint, a path, a gear, a rack and pinion and a pulley among them, as the world would solve them. A spring of frequency, such as one that softens a limit or drives a motor of position, takes the mass that it moves in the tree, so it holds a heavy arm at the frequency that it asks for instead of giving way under it. The world leaves those joints out of its own step, and the load of each is the one that the tree held it with, so its break force weighs the whole tree. A dynamic body on the other side of a joint or a contact moves back in the solve with its gravity and with the static and kinematic bodies that hold it up, so a crane on a pulley holds against its counterweight and a link that rests on a crate does not sink into it, while the world solves the contacts of that body with other dynamic bodies. Where a joint ties the parents of two articulations together, each tree meets the other parent as a body with its own mass alone, without the tree that hangs from it, so a joint that must hold both trees tight belongs inside one articulation. A root that hangs from a parent takes any joint but `free`, and while the parent is gone or its node is off the tree sleeps where it stands.

```lua
local cart = world:addBody({shape = physics3d.newBox({1.2, 0.6, 2}), position = {0, 0.3, 0}, mass = 80})
local arm = world:addArticulation({parent = cart, links = {
    {joint = 'revolute', shape = physics3d.newBox({0.1, 1.2, 0.1}), position = {0, 1.2, 0.8}, mass = 6, point = {0, 0.6, 0.8}, axis = {1, 0, 0}, damping = 20, stiffness = 400},
}})
arm:setJointTarget(1, 0.6)
```

## Who collides with whom

Every body has a category, a mask and a group, which together are its collision filter. Two bodies collide when the category of each one shares a bit with the mask of the other. A filter belongs to the whole body, so every part of its shape collides the same way, and a body whose parts should collide differently is several bodies held by a fixed joint.

The list `categories` of the section `physics3d` of `haylen.json` names up to 32 categories, one for each bit, and the options and properties of bodies take the names.

```json
{
    "physics3d": {
        "categories": ["ground", "player", "enemy", "pickup"]
    }
}
```

```lua
world:addBody({shape = hero, category = 'player', mask = {'ground', 'enemy', 'pickup'}})
world:addBody({shape = coin, category = 'pickup', mask = 'player', sensor = true})
```

The group decides before the category and the mask. Bodies that share a negative group never collide, such as the parts of one ragdoll or one vehicle, while each ragdoll takes a group of its own so the ragdolls still hit each other. Bodies that share a positive group always collide, even when their masks leave each other out.

The world keeps bodies that never move, bodies that move and sensors apart, so bodies that never move never test each other, and a sensor never tests another sensor. A [query](#finding-bodies) of the world, such as a ray, finds only the bodies whose category shares a bit with the mask of the query.

### Rules for contacts

Filters decide for each body alone. Rules decide for pairs: a ghost that passes through walls but still stands on the ground, or a player that slides on ice while crates keep their grip. A script describes them as data in the property `world.contactRules`: the pairs of categories or groups whose bodies never touch, and the friction and restitution that contacts between two categories take. The world reads them on the threads of its steps, so they need no listener of C++. A material rule replaces what the two bodies combine, and a rule without `second` matches every body. The [reference](../lua-api/physics3d.md#contact-rules) lists every key.

```lua
world.contactRules = {
    ignore = {{first = 'ghost', second = 'walls'}},
    materials = {{first = 'player', second = 'ice', friction = 0.02}, {first = 'ice', restitution = 0}},
}
```

## Characters

A character that a player controls moves differently from a crate. It should stand still on a slope, step onto a stair, stick to the floor running down a hill, ride a lift and stop at a wall without bouncing. A `Character3D` does all of that. Its world moves it before every step by its velocity, in C++, through the collision of its shape, and it pushes the bodies it walks into with its strength. It has a body of the world that moves with it, a kinematic body of its shape, so a crate lands on its head, a ray finds it and a body runs into it. A character made with `innerShape = false` has no body, so bodies meet it only as it pushes them and queries never find it. Two such characters block each other as characters, never through their bodies.

A [`RigidCharacter3D`](../lua-api/physics3d.md#rigidcharacter3d), which `world:addRigidCharacter` makes, is the other kind of character: a dynamic body with its rotation locked, which the solver moves, so gravity pulls it, an explosion throws it and it pushes crates by its mass. It finds its ground after every step as a `Character3D` does and reads the same way, but it walks no stairs and does not stick to the floor, so it suits characters that the world should throw around more than characters that a player steers precisely. A `Character3D` pushes a rigid character as it pushes any body, a rigid character runs into the body of a `Character3D`, and two rigid characters collide as bodies do. A `Character3D` made without a body never stops a rigid character, and only moves out of its way. The [reference](../lua-api/physics3d.md#character3d) lists its options.

```lua
local standing = physics3d.newCompound({{shape = physics3d.newCapsule(1.8, 0.3), position = {0, 0.9, 0}}})
local hero = world:addCharacter({shape = standing, stepHeight = 0.35})
```

The velocity of a character is its own, such as the run of the player, and the character adds the velocity of the ground it stands on, so it rides a moving platform without the app doing anything. While nothing holds it, gravity pulls it, and once it lands its fall stops. A wall takes the part of the velocity that points toward it, so the character slides along the wall, while a crate that it pushes takes nothing. A jump sets an upward velocity while it stands on the ground, and a ceiling ends the rise at once.

The character stands still on slopes up to `maxSlopeAngle` and walks up them at full speed, so the sideways part of its velocity is how fast it walks along the ground, uphill and downhill alike. A slope steeper than `maxSlopeAngle` holds the character as a wall does, and it slides down such a slope while nothing else holds it. The method `character:ground()` tells that it stands on steep ground, with the normal of that ground. A stair up to `stepHeight` is a step it walks onto. The round bottom of a capsule reaches a little higher, since an edge just above the step meets the round bottom at a slope the character can climb, so a capsule mounts edges up to `stepHeight + radius * (1 - cos(maxSlopeAngle))`, about 0.51 meters for the default step and slope and a radius of 0.3, and a taller edge blocks it. A shape whose capsule a compound lifts by half its height puts the feet of the character at its position, so the position is where it stands. Crouching is a switch to a shorter shape, and standing up again switches back only where the taller shape fits, so a low ceiling keeps the character crouched.

## Vehicles

A vehicle is a body held up by wheels that act on their own: each wheel casts down to the ground in every step, a spring of its suspension pushes the body up, and the friction of its tire drives, brakes and steers. A [`WheeledVehicle3D`](../lua-api/physics3d.md#wheeledvehicle3d), which `world:addWheeledVehicle` makes, is a car or, with the option `lean`, a motorcycle. Its engine turns the wheels through a gearbox, automatic by default, and through differentials, which split the torque between two wheels, so a car with one differential on its front wheels is front-wheel drive and one with differentials on both axles drives all four. Anti-roll bars between the wheels of an axle keep the body from rolling in turns, and a center of mass below the middle of the body keeps a car from tipping over. A motorcycle needs its center of mass at the bottom of its body, where its engine sits, for its lean to hold it upright while it stands, since one with its mass higher falls over at rest.

The vehicle owns its body, the chassis, which `vehicle.body` returns, so it collides, sleeps and reports contacts as any body does. The app drives it by its input: `forward` is the throttle, which reverses an automatic gearbox below 0, `right` steers, and `brake` and `handBrake` slow it down. A vehicle that stands with its brake on falls asleep, also while the app sets the same input in every frame, and wakes as soon as the input changes, so it rolls once the brake lets go on a slope. The wheels report where their models go after every step, so a scene draws them where the vehicle put them.

A key or a button jumps from no steering to the whole lock in one frame, which at speed asks the tires for more grip than they have and can roll the car. So the steered wheels never jump: they turn toward `right` at `steeringSpeed` radians per second, as the hands of a driver turn a wheel, and their lock shrinks with speed toward the share `highSpeedLock` of their `maxSteerAngle`, which they reach at `highSpeed` meters per second, as a driver steers less on a highway than in a parking lot. The property `steering` reads where the wheels are on their way. The defaults let a keyboard drive a car calmly, a stick gets the same easing, and an arcade car that should turn at once takes a higher `steeringSpeed` and a `highSpeedLock` of 1.

```lua
local car = world:addWheeledVehicle({
    shape = physics3d.newBox({1.8, 0.6, 4}),
    position = {0, 1, 0},
    centerOfMass = {0, -0.3, 0},
    wheels = {
        {position = {-0.9, -0.3, -1.4}},
        {position = {0.9, -0.3, -1.4}},
        {position = {-0.9, -0.3, 1.4}, maxSteerAngle = 0},
        {position = {0.9, -0.3, 1.4}, maxSteerAngle = 0},
    },
    differentials = {{leftWheel = 1, rightWheel = 2}},
    antiRollBars = {{leftWheel = 1, rightWheel = 2}, {leftWheel = 3, rightWheel = 4}},
})

function Scene:fixedUpdate(seconds)
    car.forward = input.value('throttle')
    car.right = input.value('steer')
    self.world:step(seconds)
end
```

A [`TrackedVehicle3D`](../lua-api/physics3d.md#trackedvehicle3d), which `world:addTrackedVehicle` makes, runs on two tracks, such as a tank or a bulldozer. Each track lists its wheels and names the driven wheel, which the engine turns through the gearbox, and the track turns its other wheels at the same speed. A track grips the ground under all of its wheels with much more friction than a tire along its direction, so a tracked vehicle climbs slopes that a car of the same mass cannot, while its links slide across it, so it can turn. It has no steering wheels: it steers by running its tracks at different speeds. The inputs `leftRatio` and `rightRatio` set how fast each track runs as a share of the speed the engine gives it, so `0.5` on one side turns toward that side, and a ratio of `-1` on one side with the throttle open turns the vehicle on the spot. A turn drags the tracks sideways over the ground, and the longer the tracks and the more they hold sideways, the more force it takes. A heavy tank that stands almost still in such a turn needs a lower `lateralFriction` of its wheels or an engine with more torque.

```lua
function Scene:fixedUpdate(seconds)
    local throttle, steer = input.value('throttle'), input.value('steer')
    local inner = 1 - 0.5 * math.abs(steer)
    if throttle == 0 and steer ~= 0 then
        throttle, inner = math.abs(steer), -1
    end
    tank.forward = throttle
    tank.leftRatio = steer < 0 and inner or 1
    tank.rightRatio = steer > 0 and inner or 1
    self.world:step(seconds)
end
```

A [`Boat3D`](../lua-api/physics3d.md#boat3d), which `world:addBoat` makes, drives a body that floats on water, a force field of the kind `'buoyancy'`. The water floats the hull by the volume it has under the surface, and the boat adds what a hull and a propeller do. A propeller at `thrustPoint` pushes the hull while it is under the surface, and the rudder turns that push, so a propeller behind the center of mass turns the bow toward the side the rudder steers to. The water holds the hull much more across its direction than along it, so the boat goes where it points instead of sliding sideways, and slows its turns. A boat without input only slows its hull and leaves a hull that sleeps alone, so in still water its hull falls asleep as any body that floats does.

```lua
local boat = world:addBoat({body = hull, water = lake, thrustPoint = {0, -0.4, 2.4}, maxThrust = 12000})

function Scene:fixedUpdate(seconds)
    boat.forward = input.value('throttle')
    boat.right = input.value('steer')
    self.world:step(seconds)
end
```

### Tires

A tire grips the ground by its friction, and its friction depends on how much it slips. The slip ratio says how much faster or slower the tire turns than the ground passes under it, from 0 while it rolls with the ground to 1 when it is locked and slides, and past 1 when the engine spins it on the spot. The slip angle says how far the ground passes under it across its direction, in radians. Each wheel of a `WheeledVehicle3D` holds two friction curves: `longitudinalFriction` over the slip ratio and `lateralFriction` over the slip angle, each a list of `{slip, friction}` points joined by straight lines. The default is a road tire. Its friction climbs to 1.2 at a slip ratio of 0.06 or a slip angle of 0.05 radians, about 3 degrees, and falls to 1 once the tire slides. A wheel that holds turns exactly with the ground, and its tire pushes along it with whatever the engine or the brake asks for, up to that peak. A wheel spins or locks only when they ask for more. The friction of the ground combines with the curve, so the same tire grips less on ice than on asphalt. The function [`vehicle:wheel`](../lua-api/physics3d.md#vehiclewheelindex) tells both slips after each step, so an app plays the sound and the smoke of a skid from what the tire really does.

A tire pushes the ground with at most the peak of each of its frictions times the load on it, and both pushes together stay within the ellipse of those two peaks. The force that drives or brakes the wheel takes its share of the ellipse first, and the grip across the wheel keeps what is left. So a tire that rolls under a little drive still grips across almost all it can, while a wheel that spins under power or locks under the brake slides sideways, as a real tire does. A car with front-wheel drive that turns at its full lock with the throttle open slides wide instead of spinning or rolling over. Without traction control, a car with rear-wheel drive turns tighter under the throttle and holds its full lock off the throttle and at a part throttle, while the full throttle spins its rear wheels and swings its rear out, and so does the hand brake.

A keyboard knows only the full throttle and none, and the full power of a strong engine asks the tires for more than they have, so the rear of a car whose rear wheels drive would swing around in its first corner. The option `tractionControl` holds that power back, as the traction control of a road car does. In every step each driven wheel gets only the power that its tire still grips after what the turn takes, so the car speeds up with the whole grip of its tires on a straight road and keeps its line in a corner with the throttle held down. It is a share from `0`, off, to `1`, whole, and `1` is the default. A smaller share lets the tires slip up to one over the share times as far, so an app picks how much each of its cars drifts.

```lua
local drifter = world:addWheeledVehicle({
    shape = physics3d.newBox({1.8, 0.6, 4}),
    position = {0, 1, 0},
    centerOfMass = {0, -0.3, 0},
    wheels = {
        {position = {-0.9, -0.3, -1.4}},
        {position = {0.9, -0.3, -1.4}},
        {position = {-0.9, -0.3, 1.4}, maxSteerAngle = 0},
        {position = {0.9, -0.3, 1.4}, maxSteerAngle = 0},
    },
    differentials = {{leftWheel = 3, rightWheel = 4}},
    tractionControl = 0.2,
})
```

An automatic gearbox takes `switchTime`, half a second by default, for each shift, and the engine pushes nothing until the clutch bites again. That short pause is the shift and not the traction control, so a sporty car takes a shorter `switchTime` and `clutchReleaseTime`. Without traction control an automatic gearbox stays in its gear while a wheel that it drives spins, since the engine then turns faster than the car goes, so a car that slides in first gear keeps the strong push of that gear until the throttle eases.

Road cars are set up to slide wide before their rear lets go, which keeps them calm in the hands of a driver. A car with rear-wheel drive gets that from rear tires that hold a little more across the wheel than the front ones, as the wider rear tires of a road car do:

```lua
local rearTire = {{0, 0}, {0.05, 1.4}, {0.35, 1.2}}
local car = world:addWheeledVehicle({
    shape = physics3d.newBox({1.8, 0.6, 4}),
    position = {0, 1, 0},
    centerOfMass = {0, -0.3, 0},
    wheels = {
        {position = {-0.9, -0.3, -1.4}},
        {position = {0.9, -0.3, -1.4}},
        {position = {-0.9, -0.3, 1.4}, maxSteerAngle = 0, lateralFriction = rearTire},
        {position = {0.9, -0.3, 1.4}, maxSteerAngle = 0, lateralFriction = rearTire},
    },
    differentials = {{leftWheel = 3, rightWheel = 4}},
    antiRollBars = {{leftWheel = 1, rightWheel = 2}, {leftWheel = 3, rightWheel = 4}},
})
```

A drift car takes little `tractionControl` or none, with the same curves on every wheel or rear tires that grip less, and an arcade car takes higher curves on every wheel. The [reference](../lua-api/physics3d.md#worldaddwheeledvehicleoptions) lists the keys of a wheel.

### Vehicles made of nodes

A car of a scene is often a tree of 3D nodes: a node for the body with the model of the chassis, and a node at each wheel with the model of the tire. The `vehicle3d` component turns such a tree into a vehicle without code that copies poses. Its node is the chassis, and each child node with a `vehicleWheel3d` component is a wheel, placed where the suspension holds it. The component builds the vehicle in the physics world of the world of the tree, and after every update of the scene it moves its node to the chassis and turns the children of each wheel node, the models, as the wheel spins, steers and rides its suspension. So the wheel nodes keep their places, and a tree that is saved and loaded again builds the same vehicle.

The component reads its wheels from its children. Two wheels at the same distance along the length of the chassis are an axle, the left one at the lower `x`. A driven axle gets a differential, a lone driven wheel, such as the rear wheel of a motorcycle, gets one of its own, and the engine splits its torque evenly among them. Each axle gets an anti-roll bar of `antiRollStiffness`. A wheel takes the friction curves of its tire in `longitudinalFriction` and `lateralFriction`, as the [tires](#tires) of a `WheeledVehicle3D` do, and grips as a road tire without them. A vehicle whose `drive` is `'tracks'` runs on two tracks instead: each wheel names its `track`, `'left'` or `'right'`, and the driven wheel of each track, and takes the frictions of its track in `trackLongitudinalFriction` and `trackLateralFriction`. A change of a property, a wheel added or removed, or another world builds the vehicle again, and a rebuild in the same world keeps the chassis where it is and moving as fast as it was. The vehicle of a node that is off leaves the world with its chassis and the joints that hold it. Once the node turns on again, it builds where its node stands and starts at rest, with the input that its driver last gave it.

```lua
local input = require('haylen.input')
local m = require('haylen.math')
local nodes = require('haylen.nodes')
local nodes3d = require('haylen.nodes3d')
local physics3d = require('haylen.physics3d')

local nodesWorld = nodes.newWorld()
local world = physics3d.world(nodesWorld, {interpolate = true})
local tree = nodes3d.tree(nodesWorld)

local car = tree:add({name = 'car', position = m.vec3(0, 1, 0)})
local chassis = car:addComponent('vehicle3d', {size = m.vec3(1.8, 0.6, 4), mass = 1300})
local rearTire = {{0, 0}, {0.05, 1.4}, {0.35, 1.2}}
for index, place in ipairs({{-0.9, -1.4, true}, {0.9, -1.4, true}, {-0.9, 1.4, false}, {0.9, 1.4, false}}) do
    local front = place[3]
    local wheel = car:add({name = 'wheel' .. index, position = m.vec3(place[1], -0.3, place[2])})
    wheel:addComponent('vehicleWheel3d', {radius = 0.4, driven = not front, maxSteerAngle = front and 0.5 or 0, lateralFriction = not front and rearTire or nil})
end
local vehicle = physics3d.vehicle(chassis)

function Scene:fixedUpdate(seconds)
    vehicle.forward = input.value('throttle')
    vehicle.right = input.value('steer')
    world:step(seconds)
end
```

The handle `physics3d.vehicle(component)` drives the vehicle with the inputs of both kinds, `forward`, `right`, `brake` and `handBrake` for wheels and `leftRatio` and `rightRatio` for tracks, and reads its engine, its gear, its wheels and its chassis once it built. The inputs stay with the component, so they carry over a rebuild. In C++, `Physics3DPlugin::getWorld` gives a `nodes::World` its physics world, and `physics3d::Vehicle3D` is the same handle, made from the `nodes::Component` of the component.

## Soft bodies

A soft body is a cloth, a rope or a soft volume whose vertices move on their own, held together by constraints, such as a flag that waves, a rope that swings, a curtain that a character pushes aside or a jelly that wobbles. The world moves its vertices in every step on the threads of the step, and they collide with the rigid bodies of the world and push them, so a ball sinks into a trampoline and a crate rests on a hammock.

A soft body starts from a template, a [`SoftBodyShape3D`](../lua-api/physics3d.md#softbodyshape3d), which holds the vertices at rest, the faces and the constraints and never changes, so many soft bodies share one, as many bodies share a shape. The makers `physics3d.newCloth`, `physics3d.newRope`, `physics3d.newSoftBox` and `physics3d.newSoftSphere` make the common templates, and `physics3d.newSoftBodyShape` takes the vertices and faces of a mesh of the app, such as the cape of a model, on the task pool with its asynchronous form.

```lua
local flag = world:addSoftBody({
    shape = physics3d.newCloth({width = 2, height = 1.2, columns = 21, rows = 13, pin = 'leftEdge'}),
    position = {0, 4, 0},
})
local wind = world:addForceField({kind = 'wind', position = {0, 4, 0}, size = {10, 6, 10}, strength = 6, direction = {0, 0, 1}})
```

### Constraints and stiffness

The faces of a template give an edge along each of their sides, which keeps two vertices at their rest distance, an edge across each quad of two faces, which resists shear, and a bend between each two faces, which resists folding. The compliance of each kind is how much it gives under a force, in meters per newton, so `0` holds it as rigid as the solver can and a larger value makes it stretchier. A bend of `'distance'` costs little and suits cloth that starts flat, and `'dihedral'` holds the angle between the faces, which suits a mesh that starts bent, such as a hat. Tetrahedra keep the volume of a solid, which a soft box fills itself with, and the pressure of a soft body fills a closed surface like a balloon.

The solver runs `iterations` passes over the constraints in each collision step of the world, so more passes hold a cloth stiffer and cost more. A long cloth or rope that hangs from its pinned vertices stretches under its own weight when the solver runs out of passes, and a tether solves that at almost no cost: it keeps each vertex within its rest distance of the nearest pinned vertex, so the cloth never hangs longer than it is. A vertex that lies as far from several pinned vertices takes a tether to each of them, such as the middle of a cloth pinned at its four corners, so a symmetric cloth hangs from all its pins alike. A pinned cloth takes geodesic tethers, along its edges, and a pinned rope straight ones. The quads of a cloth split along alternating diagonals, so the cloth has no grain that leans it to one side while the solver runs out of passes.

### Pressure

The pressure of a closed surface, such as the sphere of `physics3d.newSoftSphere`, is the amount of gas inside times the gas constant and the temperature, in pascals times cubic meters, so the push on each face is the pressure divided by the volume. The solver adds that push to the speed of every vertex in each pass, before the edges pull the surface back, so the surface comes to rest only where its edges can give a little and the push is small for the mass of each vertex. A ball whose edges give `0.0001` meters per newton and have no bends, the template of `physics3d.newSoftSphere`, rests and falls asleep on a floor, while edges that cannot give, or a push far larger than the weight of the ball, keep its vertices shaking, and the friction of each vertex on the floor turns that shaking into a slow crawl.

The push on each vertex grows with the pressure and shrinks with the mass, about `pressure * 3 / (radius * mass)` meters per second squared for a sphere. A ball rests at the default 5 passes while that push stays near ten times gravity or less, such as a ball of 20 kilograms and a radius of half a meter at a pressure of 267, which holds it round, and more `iterations` let a lighter ball take a higher pressure. A light balloon of 1 kilogram and half a meter keeps shaking at any pressure that holds it round within the passes that a frame affords, so a ball that rests on the ground takes a heavier mass.

```lua
local ball = world:addSoftBody({
    shape = physics3d.newSoftSphere({radius = 0.5, rings = 8, segments = 16, mass = 20}),
    position = {0, 1, 0},
    pressure = 267,
})
```

### Pinned and attached vertices

A pinned vertex keeps its place against every force, so a curtain hangs from its rail. The app moves pinned vertices with `softBody:moveVertices`, which gives each the velocity that takes it to its target in the time, as a kinematic body moves, so the cloth around it follows smoothly. A vertex attached to a body with `softBody:attach` follows that body in every step, such as a flag on the pole of a moving ship or a rope tied to a crate that a crane lifts. The body drags the soft body and feels none of its pull, so a rope that must pull its body back is a chain of bodies and joints instead.

### Cloth on characters

Cloth on a character follows the skeleton through a skin: the template names the joints that each skinned vertex follows, with their inverse binds, as the skin of a glTF model does, and `softBody:skin` takes the matrices of the joints in the world before every step. Each skinned vertex moves within its `maxDistance` of where the skin puts it, so a vertex of 0 stays on the body, such as the shoulders of a cape, and the hem swings freely. A back stop keeps a vertex out of the body under the cloth without a collision shape for every limb.

### Drawing a soft body

The mesh that draws a soft body takes its indices from `shape:faces()` once, and its positions and normals from `softBody:readPositions` and `softBody:readNormals`, which copy every vertex into a float buffer in one call, so a cloth of thousands of vertices updates without a call of Lua for each vertex.

### What soft bodies meet

Soft bodies collide with the rigid bodies whose filters they meet, static, kinematic and dynamic, and never with each other. The queries of the world, sensors and virtual characters find rigid bodies alone, so a ray aims through a curtain and a trigger ignores the flag in its area. Wind fields push soft bodies, while the other force fields and water act on rigid bodies alone.

## Ragdolls and physical animation

A ragdoll is a character whose bones are bodies, so it falls, tumbles and lands as a body does, such as a character knocked out by an explosion. A [`Ragdoll3D`](../lua-api/physics3d.md#ragdoll3d), which `world:addRagdoll` makes, takes the [skeleton](animation.md) of the character and a part for each bone that has a body, usually the hips, the spine, the head and the upper and lower limbs, while the fingers and other small bones follow the parts above them. Each part is a solid shape in the space of its bone, joined to the part of its nearest ancestor bone by a swing twist joint at the bone, whose cone limits how far the limb swings and whose twist limits how far it turns around itself. The bodies of a joint never collide with each other, while the other parts do, so an arm rests on the chest instead of passing through it.

```lua
local ragdoll = world:addRagdoll({skeleton = skeleton, parts = parts, position = hero.position})
ragdoll:setPose(hero.pose, {position = hero.position, rotation = hero.rotation})
```

A ragdoll works in three ways, and a character moves between them as its story goes:

- Limp, with its motors off, it falls under gravity and the hits it takes, which is the ragdoll of a knocked out character.
- Kinematic, it moves its parts along the animation with `ragdoll:moveToPose` before every step, so the animated character pushes crates and knocks over what it walks into, while nothing pushes it back. Once the ragdoll turns dynamic it keeps the velocity of each part, so a character hit while running falls on with the speed of its run instead of stopping in the air.
- Driven, its motors follow the pose of the animation with `ragdoll:driveToPose` by the strength `motorStrength`, from 0, limp, to 1. This is physical animation: the character plays its animation while the hits it takes push its limbs, and a strength that falls over a second blends a character that stands into one that goes limp, or the other way around.

A part can come off, such as an arm that a blast tears away: removing the joint of the part with `ragdoll:joint(part):remove()` lets the limb fly off with every part below it, and removing its body takes it out of the world. The parts that are left go on as before, and the bone of a part without a body keeps the animation.

A ragdoll that lies still hands its pose back with `ragdoll:readPose`, which writes the local transforms of its bones into a pose and returns the placement of the skeleton. The bones keep the scale that the pose gives them, whatever it is, such as a skeleton exported in centimeters or a figure that an animation squashes, while the shapes of the parts keep their size. An animation then blends from that pose into a clip that gets up, so the character rises from where and how it fell.

A character that an [animator](animation.md) plays joins its ragdoll through the skeleton modifier `ragdoll.modifier`, which runs after the clips, the layers and the other modifiers of the animator wrote the pose, so the ragdoll follows the animation without a line of code in the frame. A kinematic ragdoll moves its parts to that pose in every update and leaves the pose to the animation, so the character walks and pushes crates. A dynamic ragdoll takes that pose as the target of its motors, and the animator shows where its bodies stand, mixed with the animation by the weight of the modifier. The flow of a character that falls and gets up is then a few lines:

```lua
local ragdoll = world:addRagdoll({skeleton = skeleton, parts = parts})
ragdoll.kinematic = true
animator:addModifier('ragdoll', ragdoll.modifier)

-- A hit knocks the character over: the ragdoll falls on with the speed of the animation.
function hero:knockOver()
    ragdoll.kinematic = false
    ragdoll.motorStrength = 0
end

-- Once it lies still, the node moves under the hips, the clip that gets up starts, and the animation takes over from the fallen ragdoll.
function hero:getUp(position, heading)
    node.position, node.rotation = position, heading
    animator.clip = 'getUp'
    animator:fadeModifier('ragdoll', 0, 0.5)
end

-- Once the clip ends, the ragdoll follows the animation again from where the animation is.
function hero:stand()
    ragdoll.kinematic = true
    ragdoll.modifier:reset()
    animator:fadeModifier('ragdoll', 1)
end
```

The bodies of the fallen ragdoll stay in the world while the weight fades, so the blend starts exactly from how the character lies wherever the node moves. A motor strength between 0 and 1 gives a hit reaction: the dynamic ragdoll keeps playing the animation through its motors while hits push its limbs, and a weight below 1 shows only part of what the hits did. While the weight of the modifier is zero the modifier does not run, so a kinematic ragdoll follows the animation only while the weight is above zero. The node of the animator carries no scale, since the bodies have none.

The bodies of the physics world of a tree are also the ground of the [skeleton modifiers](animation.md#skeleton-modifiers) of the animators in it, so the kind `footPlacement` stands the feet of a character on the steps and slopes of the world and `pose:castGround` of a kind of a script casts against them, among the categories that each names.

## Physics of glTF files

A glTF file can carry its physics: which nodes are bodies, the shapes they collide with, their materials, the triggers and the joints between them. A modeling tool writes them with the extensions `KHR_physics_rigid_bodies` and `KHR_implicit_shapes`, and `world:addGltf(document)` adds them to a world as a [`GltfPhysics3D`](../lua-api/physics3d.md#gltfphysics3d), where the nodes of a scene of the document stand. Haylen reads the drafts of both extensions as the Khronos Group published them on 20 January 2026. glTF 2.1 makes those shapes a part of the core of the format, and Haylen reads them there once glTF 2.1 is released.

```lua
local level = gltf.read('models/level.gltf')
local physics = world:addGltf(level, {position = {0, 0, -20}})
local door = physics:body(level.nodes[6])
```

Each part of the file becomes a part of the world:

| Part of the file | What the world makes |
| --- | --- |
| A node with a `motion` | A dynamic body, or a kinematic one with `isKinematic`, at the node, made of the colliders of the node and of the children that move with it, which a compound joins. Its `mass`, `centerOfMass`, `inertiaDiagonal`, velocities and `gravityFactor` become those of the body. |
| A `collider` outside every node with a motion | A static body at the node. |
| A `trigger` | A sensor body. A trigger inside a moving body is a kinematic sensor that takes its place in that body again after every step and never reports that body, and a trigger of `nodes` joins the triggers of those nodes. |
| A `joint` | A joint of six degrees of freedom between the bodies of the two nodes, or between one body and the world. As in the file, its limits and drives measure the connected node against the node of the joint. Its limits fix, limit or keep in a cone the axes of the frame of the node, where a limit of one axis with only a `min` or only a `max` leaves the other side free, and its drives become motors of position of those axes, whose `stiffness` pulls to the `positionTarget` and whose `damping` pulls to the `velocityTarget`, with forces or with accelerations. A drive without a `stiffness` and a `damping` pushes nothing, so its axis takes no motor. |
| A physics material | The `dynamicFriction`, since a body has one friction, the `restitution` and the combine rules. When two touching bodies combine by different rules, the rule that comes later in `average`, `minimum`, `multiply` and `maximum` wins. |
| A collision filter | The categories of the body, its collision systems, which are names of `physics3d.categories` in `haylen.json`, or every category without one, and its mask, the systems it collides with, or all but those it does not. |

Shapes stand in the space of their node, sized by the scale of the node in the world, and a negative scale mirrors them with the model. The velocities, the limits and the drives of a mirrored node mirror too, so a left arm made from the right one with a scale of `-1` on `x` moves as its mirror image. A box takes the scale on every axis, a sphere needs the same scale on every axis, and a capsule or a cylinder the same scale on `x` and `z`, taking the scale along `y` for its height. A cylinder with a radius of zero at one end is a cone. A plane without an end that collides from above is the space under it, and any other plane is a rectangle. A mesh is a triangle mesh, which only static and kinematic bodies take, or the hull of its positions with `convexHull`, with the morph weights of the node applied. A collider scaled to zero on every axis has no shape.

A file whose physics the world cannot hold fails with a sentence that names the file, the node and what to change, and adds nothing. The world refuses:

- A moving node without a collider in it or in its children.
- A sphere scaled unevenly, a capsule or a cylinder scaled unevenly across its height, and a capsule with a radius of zero at one end.
- A triangle mesh in a dynamic body.
- An `inertiaOrientation` that turns the inertia, since a body takes its inertia along its own axes.
- The colliders of one body with different physics materials or collision filters, since a body has one of each.
- A joint whose two nodes are turned differently, a soft limit of the turns of a joint, a limit of a turn that is uneven on its two sides when another axis is the twist of the joint, limits of the distance or the turn along more than one axis that allow motion, and cones around two different axes.

A joint whose two nodes do not move, or move with one body, holds nothing, so the world makes no joint for it.

### Baking convex hulls

A dynamic body collides only with convex shapes, so a collider that is the triangle mesh of a concave model, such as a chair or a car, makes the world refuse the body. The command `haylen app bake collision` splits each such mesh into convex hulls ahead of time with V-HACD, and writes them into the file: every hull becomes a mesh of its points and a child of the node of the collider, whose collider is the hull of that mesh, with the material and the filter of the collider it replaces. The body then loads as a compound of the hulls. The [command reference](../reference/commands.md#app-bake-collision) lists its options.

```sh
haylen app bake collision --model models/chair.glb --max-hulls 16
```

## Contacts and events

A world tells the app what happened in a step through the events that `world:on` connects to, such as `contactBegin` when two bodies start touching or `sensorBegin` when a body enters a trigger zone. A listener ends with its owner, so the listeners of a scene end when it unloads. The [reference](../lua-api/physics3d.md#contacts-and-events) lists every event and the tables its listeners receive.

| Event | When it runs | Suits |
| --- | --- | --- |
| `contactBegin` and `contactEnd` | Two solid bodies start or stop touching. | Whether a character stands on the ground, a crate that lands on a plate. |
| `contactPersist` | Two bodies keep touching, once in each step. | A conveyor, a pressure plate that reads the weight on it. |
| `hit` | Two bodies meet faster than `hitThreshold`. | Impact sounds, sparks, damage. |
| `sensorBegin` and `sensorEnd` | A body enters or leaves a sensor. | Checkpoints, pickups, water, the reach of a door. |
| `bodyWake` and `bodySleep` | A body wakes or falls asleep. | Showing debris that moves, freezing the model of a body that rests. |
| `jointBreak` | A step breaks a joint. | A bridge that collapses, a chain that snaps. |

Each body has switches for its events: `contactEvents` and `sensorEvents`, which start on, and `persistEvents`, `hitEvents` and `sleepEvents`, which start off. A world of thousands of pieces of debris turns off the events nobody hears, which also saves their cost.

A body that falls asleep keeps its contacts. Its pairs raise no events while it sleeps, and when it wakes a contact goes on without a new begin, or ends after the first step awake if the bodies no longer touch. A body that is removed or turned off ends its contacts in the next step.

```lua
local coin = world:addBody({type = 'static', shape = physics3d.newSphere(0.3), position = {4, 1, 0}, sensor = true})

world:on('sensorBegin', function(event)
    if event.sensor == coin and event.visitor == hero then
        score = score + 1
        coin:remove()
    end
end, {owner = self})
```

### What a contact tells

A contact tells where the bodies touch, up to four points, the normal from the first body toward the second, how fast they closed in before the step solved them, the impulse that the solver applied along the normal at each point, and the impulse of friction along the surface. The solver works out friction for each contact as a whole, not for each point, so a contact reports one friction impulse and its points report only how hard they press. The approach speed reads the velocities that the bodies had as each collision step began, before its gravity and forces, so it is about 0 for bodies at rest, and a body asleep reads at rest. A body that rests presses with its weight, so the normal impulses of its points add up to its weight over one collision step, and an impact shows a large impulse in the step it lands. The approach speed suits sounds, since it does not depend on the mass, and the impulse suits damage, since a heavy crate hurts more than a light one at the same speed.

### Events and threads

The threads of a step find the contacts at once, so the world records them under a lock into lists that it reuses, and hands them to Lua on the thread of the frames once the step ends, sorted by their bodies. No listener of Lua ever runs on another thread, and two runs that step alike report the same events in the same order. Once the lists grew to the most events of a step, the steps that report events allocate nothing.

A C++ plugin that must act inside a step, such as one that lets bodies pass through one-way platforms or makes some surfaces slippery for some bodies, adds a `physics3d::ContactListener3D` to the world with `PhysicsWorld3D::addContactListener`. Its `validate` decides whether a pair whose filters collide may touch in a step, and its `adjust` changes the friction and the restitution of a contact that begins or continues. The world calls its listeners on the threads of its step, many at once, while the bodies move, so a listener only compares the handles it receives and reads data of its own that no step changes, and never calls a method of a body or of the world. The [rules for contacts](#rules-for-contacts) of a world decide before its listeners, which never hear a pair that the rules keep apart.

```cpp
class OneWayPlatforms final : public haylen::physics3d::ContactListener3D {
  public:
    bool validate(const haylen::physics3d::Body3D& first, const haylen::physics3d::Body3D& second) override {
        return !dropping.contains(first.getId()) && !dropping.contains(second.getId());
    }

    std::unordered_set<std::uint64_t> dropping;
};
```

A plugin of any language that calls C takes part in the contacts with a `haylen.physics3d.ContactFilter3D`, which `addContactFilter` of `haylen.physics3d.Worlds3D` adds to a world under an owner and `removeContactFilter` takes out. Its `validate` and its `adjust` receive the handles of the bodies and the same contact, on the same threads. A filter answers from the two bodies, the contact and data that no step changes, and never from something that it changed itself in the same step, since the threads of a step find the contacts in any order. The filters of a world run in the order they were added for every contact. A filter that keeps a counter, draws random numbers or reads the clock in there gives another result on another machine, so a match with rollback parts. What a filter reads belongs to the plugin, so a plugin that changes it in a match saves it with the [snapshots](../network/architecture.md#the-snapshots-of-a-closed-model) of the app. This filter opens a door for the players of one team:

```c
static bool doorValidate(void* self, HaylenHandle first, HaylenHandle second) {
    const Door* door = (const Door*)self;
    return (first != door->body || !doorTakes(door, second)) && (second != door->body || !doorTakes(door, first));
}

static HaylenResult doorAdjust(void* self, const HaylenPhysics3DContactFilter3DContact* contact, const HaylenPhysics3DContactFilter3DContactMaterial* material, HaylenPhysics3DContactFilter3DContactMaterial* result, HaylenError* error) {
    *result = *material;
    return HAYLEN_RESULT_OK;
}

static HaylenResult doorHang(Door* door, HaylenHandle world, HaylenError* error) {
    static const HaylenPhysics3DContactFilter3DTable table = {doorValidate, doorAdjust};
    const HaylenPhysics3DWorlds3DTable* worlds = (const HaylenPhysics3DWorlds3DTable*)door->worlds.table;
    const HaylenObject filter = {&table, door};
    return worlds->addContactFilter(door->worlds.self, world, filter, door->owner, &door->filter, error);
}
```

## Finding bodies

Besides moving bodies, a world tells the app what lies where. A query reads the world and changes nothing, so a game asks as many as it needs between steps. The [reference](../lua-api/physics3d.md#queries) lists every query with its options.

| You want to | Use |
| --- | --- |
| Find what a line hits first, such as what the pointer touches or where a bullet lands | `world:raycast` |
| Know whether anything blocks a line, such as the sight of a guard | `world:raycastAny`, which stops at the first hit |
| Find every surface along a line, such as the walls that a laser passes | `world:raycastAll` |
| Move a shape along a path and find its first hit, such as feet that look for ground or a box that slides | `world:castShape`, `castShapeAny` and `castShapeAll` |
| Find what a shape overlaps where it stands, and how to push it out | `world:collideShape` and `world:overlapShape` |
| Find the bodies at a point, in a blast or near a box | `world:queryPoint`, `world:querySphere` and `world:queryBox` |
| Cast thousands of rays in a frame, such as the sensors of many agents | `world:raycastBatch` with a `RayBatch3D`, or `world:raycastBatchAsync` in the background |
| Keep a ray or a shape that checks after every step, such as the ground under a character | `world:addRaycast` and `world:addShapeCast` |

Rays are `Ray3D` values of [`haylen.math`](../lua-api/math.md), so the ray under the pointer comes from `m.ray3dFromView` and a line between two points from `m.ray3dBetween`. A hit tells the body, the point, the normal of the surface, the distance and, on a compound, which part it hit, so a game knows a headshot from a hit on the arm.

```lua
local hit = world:raycast(m.ray3dBetween(gun, target), {mask = {'walls', 'enemies'}, ignore = player})
if hit and hit.body.data.enemy then
    hit.body.data.enemy:damage(10)
end
```

A query finds the bodies whose category shares a bit with its mask, skips sensors unless it asks for them and never finds the bodies it ignores, such as the character that casts it.

### Rays and shapes that check every step

A character asks every step whether it stands on the ground, and a turret whether it sees its target. A `Raycast3D` or a `ShapeCast3D` does that in C++ after every step of its world, so the app reads the last hit as a property and makes no call of Lua for each step. A cast can move with a body, in the space of that body, and then never hits the body it moves with.

The world owns its bodies and joints, so `PhysicsWorld3D::addBody` and `PhysicsWorld3D::addJoint` add them in C++ as `world:addBody` and `world:addJoint` do in Lua, while a helper that acts on the world every step, such as a `Raycast3D`, belongs to the code that made it, so C++ makes it with its world, as in `physics3d::Raycast3D cast(world, options)`, and ends it with `remove` or its destructor, and Lua makes it with a method of the world, such as `world:addRaycast`, and the world keeps it until its `remove`, until the body that it depends on ends or until the world ends.

```lua
local feet = world:addShapeCast({body = hero, shape = physics3d.newSphere(0.25), position = {0, -0.7, 0}, motion = {0, -0.15, 0}})

function Scene:fixedUpdate(seconds)
    self.world:step(seconds)
    self.grounded = feet.hit ~= nil and feet.hit.normal.y > 0.7
end
```

### Many rays at once

A `RayBatch3D` holds thousands of rays, which `world:raycastBatch` casts on the workers of the job system, and its float buffers move every ray and every hit in one call. The function `world:raycastBatchAsync` casts the batch while the frames go on and resolves a promise once it ends. A change to the world, such as the next step, first finishes the casts of the batch, so a batch never sees the world in the middle of a change.

### What a query costs

A query allocates nothing once the lists it fills have grown, and a ray without end reaches only as far as the bodies of the world. A query of a box asks the broad phase alone, so it costs the least, while a sphere and a shape test the real shapes of the bodies they meet. Every point of a query lies within a thousand kilometers of the origin, far past any world that the single precision of the simulation keeps steady, and a value past it raises a sentence instead of reaching the simulation.

## Senses of agents

Physics knows what blocks a line, so the eyes and ears of agents live here. A [`Sight3D`](../lua-api/physics3d.md#sight3d) on a body finds the bodies near its eye with the broad phase, keeps those inside its cone and range, and casts one ray to each, which a wall in between stops. A [`Hearing3D`](../lua-api/physics3d.md#hearing3d) measures each noise of [`world:reportNoise`](../lua-api/physics3d.md#worldreportnoiseposition-options) at its ear, which fades over the range of the noise and can lose strength behind walls. Both act in a step hook after the simulation advanced, so they see the bodies where the step left them, and they spread their work over the job system of the world. What they find goes into an [`ai` perception](../core/ai.md#perception), whose events run as `world:step` returns. The methods `body:addSight` and `body:addHearing` make them, and a sense works until its `remove`, or until its body or its world ends, whether or not the app holds it. While its body is not enabled, it sees and hears nothing, so what it knew counts as lost.

```lua
local nodes = require('haylen.nodes')
local physics3d = require('haylen.physics3d')

local nodesWorld = nodes.newWorld()
local world = physics3d.world(nodesWorld)
local turret = world:addBody({type = 'static', shape = physics3d.newCylinder(1, 0.5), position = {0, 0.5, 0}})
local sight = turret:addSight({angle = math.pi, range = 30, eye = {0, 0.5, 0}})

sight.perception:on('perceived', function(record)
    print('Target at ' .. tostring(record.position))
end)
world:step(1 / 60)
```

In C++, `physics3d::Senses3D` holds the senses of one world, and each `Sight3D` and `Hearing3D` joins it with the options of its body. Without a job system the sights look one after another on the frame thread.

## Smooth drawing between fixed steps

A world steps at the fixed rate of the app, and the screen refreshes at its own rate, so a body drawn where it is jumps a little when frames and steps do not line up. A world made with `interpolate` keeps the transforms of the last two steps of every body that moves, and `body:renderTransform` and `world:readTransforms` with `interpolated` give each body between them by how far the frame is into the next step.

Slow motion needs `interpolate` on every display. The time scale never changes the length of a step, since steps of one length are what makes a simulation repeat exactly. So at a scale of `0.2`, a world of 60 steps per second steps 12 times in a second, and bodies drawn where they are move 12 times in it.

```lua
local world = physics3d.world(scene.world(self), {interpolate = true})

function Scene:render()
    self.world:readTransforms(self.crates, self.transforms, 1, {interpolated = true})
end
```

The method `world:readTransforms` copies the transforms of the bodies of a list of `world:newBodyList` into a float buffer in one call, seven floats for each body. The engine reads the list in place, so thousands of models follow their bodies without a call of Lua or a walk of a Lua table for each body. The method `world:writeTransforms` moves many bodies the same way.

## Step hooks

A step hook is a function that a world calls in every step, before the world advances, where forces apply, or after it, where the new positions are known. In Lua, `world:addStepHook` adds one, which ends with its owner, such as the scene that added it. A hook of Lua runs once in each step, never once for each body, so it suits a few bodies or one call that moves many, such as `world:writeTransforms`.

```lua
world:addStepHook('before', function(seconds)
    rocket:applyForce(rocket.rotation:rotate({0, 9000, 0}))
end, {owner = self})
```

C++ code adds hooks with `PhysicsWorld3D::addStepHook`, which also run when C++ steps the world. It returns a `core::Connection`, whose `disconnect` takes the function out again, and takes the `core::Lifetime` of an owner last, which ends the hook with it. The functions of `PhysicsWorld3D::addOriginHook`, which hear every shift of the origin, and of `PhysicsWorld3D::addDestroyHook`, which run once as the world ends, work the same way. A hook may add and remove hooks and destroy the world. Hooks are how the helpers of the engine and of plugins act on every body of an area in every step without a call of Lua for each one.

```cpp
// The class of the ship keeps the `core::LifetimeSource`, so the wind ends with the ship.
haylen::core::Connection wind = world.addStepHook(haylen::physics3d::PhysicsWorld3D::StepPhase::Before, [&sail](float) {
    sail.applyForce({4.0F, 0.0F, 0.0F});
}, lifetime.getLifetime());

// The wind falls earlier.
wind.disconnect();
```

## Helpers

The engine builds common objects on the step hooks of a world. Each helper runs in C++, so it costs no call of Lua for each body or each step.

| Helper | What it does |
| --- | --- |
| [`world:addForceField`](../lua-api/physics3d.md#worldaddforcefieldoptions) | An area that pulls toward a point, like a small planet, pushes one way or replaces gravity, swirls, blows wind, slows the bodies inside it or floats them as water. |
| [`world:explode`](../lua-api/physics3d.md#worldexplodeoptions) | A blast that pushes bodies away from a point, which bodies behind others can be spared from. |
| [`world:addGrabber`](../lua-api/physics3d.md#worldaddgrabberoptions) | A hand that drags a body with a mouse, a finger or a controller. |
| [`world:addChain`](../lua-api/physics3d.md#worldaddchainoptions) | A chain of rigid links whose tethers hold it at its length under a heavy load, as [joints that stretch or shake](#joints-that-stretch-or-shake) explains. |
| [`world:addArticulation`](../lua-api/physics3d.md#worldaddarticulationoptions) | A tree of links in reduced coordinates whose joints never open, as [Articulations](#articulations) explains. |
| [`world:addCharacter`](../lua-api/physics3d.md#worldaddcharacteroptions) | A character that walks on slopes and stairs, rides platforms and pushes bodies, as [Characters](#characters) explains. |
| [`world:addRaycast`](../lua-api/physics3d.md#worldaddraycastoptions) and `world:addShapeCast` | A ray or a shape that checks after every step, such as the ground under a character. |
| [`world:addSoundOcclusion`](../lua-api/physics3d.md#worldaddsoundocclusionoptions) | Rays that muffle the voices of the audio that bodies hide from the listener, as [Sound behind walls](#sound-behind-walls) explains. |

### Gravity, water and wind

A field that replaces gravity cancels the gravity of the world for the bodies inside it, so a ship on a small planet falls toward its center, and a room of other gravity pulls sideways. A field of water floats each body by the volume it has under the surface and the density of the water against the density of the body, so a crate of wood floats with half of it under the surface and a stone sinks. Wind moves its air at its own speed and drags each body toward that speed, so a light body drifts with the wind while it blows. Wind also pushes every face of a soft body by the area it shows the air, so a flag waves and a sail fills while a cloth edge-on to the wind barely moves. Fields act only on bodies that are awake and never wake a body, so a pile that rests in a field of gravity falls asleep and costs nothing, and a change of the field wakes the bodies inside it.

```lua
local sea = world:addForceField({kind = 'buoyancy', position = {0, -5, 0}, size = {200, 10, 200}, linearDrag = 0.5, angularDrag = 0.05, flow = {0.5, 0, 0}})
```

Water takes waves, a [`GerstnerWaves3D`](../lua-api/math.md#gerstnerwaves3d) whose waves have their length and height in meters and travel at the speed that deep water gives their length, so a long swell rolls faster than a short chop. Each body floats on the plane that fits the surface over its whole footprint, at the mean height of the water under it and tilted by the slope from one end of the body to the other, and moves with the mean velocity of the water there, so a crate bobs on every wave, a boat pitches over a swell longer than itself and rides through a chop shorter than itself, as a real hull does. A renderer that draws the sea evaluates the same waves at `field.time`, so what floats stays on the water that shows. The water of a [wind](surfaces.md#the-sea-of-a-wind) gives the physics its 16 longest waves, and the short ones that it adds on the GPU only show. A flow map gives each place of the water a current of its own, such as a river that runs fast in its middle and slow along its banks. Exclusions are boxes where the water never reaches, such as the hold of a boat below the water line, so the cargo in it rides the boat instead of floating out of the hull, and a box that moves with the boat never takes the water from the boat itself. Water floats a body by the volume of its shape alone, so an open hold displaces no water and a boat floats on its hull: a boat whose hold lies under the water line needs a hull light enough to carry it, such as the tanks of air at the ends of the boat of `P3D-017`. The function `field:exclusionBoxes()` returns the boxes of the exclusions where they lie now, moved and turned with their bodies, which the [water of the renderer](../lua-api/graphics3d.md#water3d) cuts away as its `exclusions`, so a dry hold shows dry.

```lua
local sea = world:addForceField({
    kind = 'buoyancy', position = {0, -50, 0}, size = {2000, 100, 2000}, linearDrag = 0.5, angularDrag = 0.05,
    waves = {{direction = {1, 0.2}, wavelength = 30, amplitude = 0.8, steepness = 0.6}},
    exclusions = {{body = boat.body, position = {0, -0.4, 0}, size = {2.4, 1.2, 6}}},
})
```

### Dragging bodies

A grabber pulls the point of a body it took toward its target with a soft spring, whose push stays below a multiple of the weight of the body. A heavy body therefore follows slower than a light one, and a body caught behind a wall never flies off when the target moves far away. The spring is implicit, as a solver solves a soft joint, and acts on the point with the mass that the point has: a push at a point far from the center of mass also turns the body, so that point moves more easily than the whole mass says, and the grabber takes that turn from the inertia of the body. So a long boat held by its bow or a plank held by a corner follows the hand as calmly as a crate held by its middle, at any frequency and any step. The ray under the pointer takes the body, and the target is the point at the same distance along the ray in the next frames.

### Sound behind walls

A sound occlusion follows voices of the audio and, after every step, casts a few rays from the listener to each of them in one batch, so the bodies of the world muffle what they hide. A wall hides a voice whole, a pillar or the edge of a door hides part of it, and the occlusion glides from one to the other, so a voice that passes behind a column fades and comes back. The rays ignore the bodies that the app names, such as the body of the player, whose capsule surrounds the listener, and the body of a machine that makes the sound.

```lua
local occlusion = world:addSoundOcclusion({direct = 0.9, reverb = 0.4, ignore = {player}})
occlusion:addVoice(machine.voice)
```

## Fracture

A [`Fracture3D`](../lua-api/physics3d.md#fracture3d) breaks dynamic bodies into pieces when a hit carries enough energy, such as a vase that falls, a crate that a car rams or a pane that a ball hits. After every step it reads the hits of the world and measures the energy of each one, the kinetic energy of the speed at which the two bodies close in for their two masses together. A body whose hit reaches its `energy` in joules is removed, and its pieces take its place with its velocity at their middles and its spin, so a spinning body flies apart as it spun, and each piece takes the share of the mass of the body that its volume holds. The pieces also keep what the body was, so the pieces of a sensor are sensors and those of a body that is off are off. The app reads `fracture.breaks` after each step to swap the mesh of the body for the meshes of its pieces, whose shapes give their triangles.

A body breaks in one of two ways. Pieces made ahead of time look best and cost nothing when the body breaks: the command `haylen app bake fracture` splits the mesh of a node of a glTF file into the cells of random points inside it, as stone and glass break, and writes each cell as a mesh and a node of a scene of its own, which `physics3d.piecesFromGltf` reads. The function `physics3d.splitVoronoi` makes the same cells while the app runs. A body without pieces breaks into convex pieces cut by planes through the point of the hit, so it splits where it was struck, which takes a solid convex shape such as a box or a convex hull.

Pieces pile up, so a fracture keeps at most `maxPieces` of them and removes the oldest first, and removes each piece once it lived `pieceLifetime` seconds. A cut that would leave a sliver thinner than `minPieceSize` across one of its faces is not made, since a sliver collides poorly, while a body thinner than that, such as a pane of glass, breaks into pieces as thick as itself.

```lua
local physics3d = require('haylen.physics3d')
local gltf = require('haylen.gltf')

local document = gltf.read('models/statue.glb')
local statue = document.nodes[3]
local fracture = world:addFracture({maxPieces = 200, pieceLifetime = 12})
fracture:addBody(statueBody, {energy = 1500, pieces = physics3d.piecesFromGltf(document, statue)})
fracture:addBody(crate, {energy = 250, cuts = 3})

function Scene:fixedUpdate(step)
    world:step(step)
    for _, broken in ipairs(fracture.breaks) do
        print('Broke into ' .. #broken.pieces .. ' pieces with ' .. math.floor(broken.energy) .. ' joules.')
    end
end
```

```sh
haylen app bake fracture --model models/statue.glb --node Statue --pieces 16
```

The app also breaks a body itself, whatever the energy, such as a crate that a bullet strikes or a wall beside a bomb. The method [`fracture:shatter`](../lua-api/physics3d.md#fractureshatterbody-point) breaks a body that the fracture holds at a point of the world and returns its pieces:

```lua
local physics3d = require('haylen.physics3d')

local fracture = world:addFracture()
local crate = world:addBody({position = {0, 1, -5}, mass = 20, shape = physics3d.newBox({1, 1, 1})})
fracture:addBody(crate, {energy = 250, cuts = 3})

local pieces = fracture:shatter(crate, {0, 1.2, -4.5})
for _, piece in ipairs(pieces) do
    piece:applyImpulse(m.vec3(0, 2, -4))
end
```

A shape that no body holds breaks with [`physics3d.cutShape`](../lua-api/physics3d.md#physics3dcutshapeshape-point-options), which returns the convex pieces of the same planar cuts.

## Debug drawing

The debug drawing `physics3d` shows what every world simulates over every view of 3D, so a person sees at once where the shapes of the bodies really are and why a body stops or falls through. Each body and soft body draws the edges of its shape, grey when it is static, green when it is kinematic, yellow when it is dynamic and red while it sleeps, and each joint draws its points and axes with the range of its limits. A character draws through its inner body, which moves with it. The drawing shows every physics world while it lives, and the key of the drawings, the console and [`debug.setDrawing`](../lua-api/debug.md#drawings) turn it on, as every drawing of the engine.

```lua
local debugging = require('haylen.debug')
local physics3d = require('haylen.physics3d')
local scene = require('haylen.scene')

scene.push({
    load = function(self)
        local world = physics3d.world(scene.world(self))
        world:addBody({type = 'static', shape = physics3d.newBox({20, 1, 20})})
        debugging.setDrawing('physics3d', true)
    end,
})
```

The drawing walks the bodies only while it is on, so a world costs nothing for it otherwise. A backend of a plugin draws its worlds through `Simulation3D::debugDraw`, and C++ draws one world into any debug drawing of a view with `PhysicsWorld3D::debugDraw`. A shape draws its edges at full detail, so a large mesh or terrain draws many lines and can reach the most lines that a view draws in a frame, which the log says once.

## Common problems and their solutions

Each problem below has a test of the test project that shows it next to its solution, in the category `Physics 3D`, whose code each section names. The tests show their worlds in 3D through the 3D renderer, with a camera that the person turns and moves, and the test reads where each body is in every frame and moves its mesh there, since the renderer knows no physics.

### Fast bodies pass through thin walls

A body moves in jumps of one step, so a body faster than its own size in one step can jump over a thin wall, as `P3D-007` shows. A body of motion quality `linearCast` sweeps its shape from where it was to where it goes and stops at the first surface, so a bullet or a fast ball never passes a wall. Give it to fast bodies alone, since a sweep costs more than a jump. A world that steps at a low rate also gains from more `collisionSteps`.

```lua
world:addBody({shape = bullet, motionQuality = 'linearCast', linearVelocity = {300, 0, 0}})
```

### Bodies bump on the edges inside a mesh

A body that slides over a mesh can catch on the edges between its triangles, as if the floor had seams, and `P3D-008` shows a crate that hops over them. The option `enhancedInternalEdgeRemoval` of a body, or of the world for every new body, removes the contacts with those edges, so the body slides smoothly. A heightfield and a mesh already leave out the edges between triangles that lie flat against each other.

```lua
local world = physics3d.world(scene.world(self), {enhancedInternalEdgeRemoval = true})
```

### Piles that jitter

A pile of bodies that rests should sleep, and `P3D-009` shows a stack that drifts apart next to one that sleeps. Leave sleeping on, and raise `velocitySteps` for a tall stack, so the solver pushes the bodies of the stack apart in more passes. Bodies of very different masses that rest on each other, such as a heavy safe on a light box, make the solver work harder, so keep the masses of bodies that stack within about ten times of each other.

### Joints that stretch

A chain of light links that holds a heavy weight stretches, since the solver moves the light links much more than the weight, and `P3D-010` shows it next to the same chain that its tethers hold at its length. The section [joints that stretch or shake](#joints-that-stretch-or-shake) explains the remedies: masses within about ten times of each other, more passes for the joint, a higher priority, fewer and longer links, a distance joint from the start of a rope to its end that keeps it within its length, and an articulation, whose joints never open.

```lua
world:addJoint('distance', anchor, weight, {point = anchor.position, secondPoint = weight.position, lower = 0, upper = ropeLength})
```

### Characters on slopes and stairs

A body pushed along as a character slides back down every slope it stops on and stalls at the first stair taller than the round bottom of its capsule. A [`Character3D`](../lua-api/physics3d.md#character3d) stands still on slopes up to its `maxSlopeAngle`, walks up them at the speed it asks for, steps onto stairs up to its `stepHeight` and sticks to the floor as it walks down, as `P3D-011` shows next to a pushed body. This one takes the shape `standing` of the example of [characters](#characters):

```lua
local hero = world:addCharacter({shape = standing, stepHeight = 0.35, maxSlopeAngle = math.rad(40)})
```

### Moving platforms that drop what they carry

A kinematic platform that the app teleports in every step has no velocity, so friction never carries what stands on it and the platform slides out from under it. The method `body:moveTo` gives the platform the velocity that takes it to its target by the end of the step, so crates and bodies ride it, and a character adds the velocity of the ground it stands on by itself, as `P3D-012` shows.

```lua
platform:moveTo({math.sin(time) * 2.5, 2, 0}, m.quat(), step)
```

### Fast rotation

A body turns no faster than its `maxAngularSpeed`, 15 pi radians a second by default, which keeps a body that a big hit sets spinning from tunneling through its neighbors by its corners. A rotor, a wheel or a propeller that must turn faster takes a higher `maxAngularSpeed`, as `P3D-013` shows, and a body that spins fast and thin also takes the motion quality `linearCast`.

```lua
local rotor = world:addBody({shape = blade, maxAngularSpeed = 200, motionQuality = 'linearCast'})
```

### Bodies too small or too large

The solver works best on bodies from about ten centimeters to about ten meters. A body of a few centimeters, such as a coin or a pebble, moves its own size in one step at a few meters a second, so it takes the motion quality `linearCast`, and its world takes a `penetrationSlop` and a `speculativeContactDistance` well below its size. A small body rolls fast, by its speed over its radius, so a marble of 16 millimeters at one meter a second turns 125 radians a second, and the default `maxAngularSpeed` of 47 brakes it until it has a higher one. A body of hundreds of meters, such as a ship or a building, holds the small bodies on it better as a compound of parts or as a static or kinematic body, and a level of kilometers keeps its bodies near the origin, since a float holds about seven digits, so a position a kilometer away keeps about a tenth of a millimeter and one a hundred kilometers away only about a centimeter.

### Scale and units

Every distance of 3D physics is in meters, so a crate one meter wide falls as a real crate does. A scene built in centimeters makes every body a hundred times bigger for the physics, so everything falls ten times slower, as `P3D-014` shows, and the tolerances of the world, which are in meters, turn far too small for it. Convert the scene to meters when it loads, such as a glTF file, which is in meters already, or scale the models of a tool that works in other units, instead of changing gravity to make the fall look right.

```lua
local crate = world:addBody({shape = physics3d.newBox({1, 1, 1}), position = {0, 5, 0}})
```

## Backends

A backend is the physics engine that simulates the worlds. The built-in backend is Jolt Physics, named `jolt`, which the [optional built-in plugin](../core/plugins.md#optional-built-in-plugins) `haylen.physics3d.jolt` adds to the registry, so an app whose plugin brings another backend removes it in `engine.remove` and ships without Jolt. Jolt is a dependency that the engine pins, and the backend lives in `engine/src/3d/physics/jolt/`, the only place of the engine that includes the headers of Jolt, which a test of the repository checks. The headers of Jolt hold inline functions that use the SIMD instructions Jolt compiles with, so a source that included them with other flags would give one function two codes.

The backends live in the `physics3d::BackendRegistry3D` of the `physics3d::Physics3DPlugin`. The plugin `haylen.physics3d.jolt` registers the built-in backend there the same way the backend of any plugin does, and new worlds take the backend that the registry selects. The app picks it by name with the key `backend` of the `physics3d` section of `haylen.json`, and without the key the registry selects the backend it got first, `jolt`, unless a plugin selects another. The key names a backend that a plugin adds later, since plugins add their backends once the plugin of 3D physics started, and a world made while the named backend is missing fails with a sentence that lists the registered backends instead of taking another one. A C++ plugin registers its own backend in its `start`, which runs after the one of the built-in plugins, and selects it. A backend joins under an owner, such as the plugin, and leaves the registry when the owner ends or when the `core::Connection` that `add` returns is disconnected. The worlds that it simulates keep it alive and go on. A selected backend that left stays selected by its name, so a new world fails with the sentence of a missing backend and never takes another one in silence.

```json
{
    "physics3d": {
        "backend": "acme"
    }
}
```

```cpp
void AcmePhysicsPlugin::start(haylen::core::Engine& engine) {
    haylen::physics3d::BackendRegistry3D& backends = engine.getService<haylen::physics3d::Physics3DPlugin>().getBackends();
    backends.add(std::make_shared<AcmeBackend>(), getLifetime());
    backends.select("acme");
}
```

Each world picks its backend when it is made, so one app runs some worlds on one backend and others on another, such as a world of a plugin backend for a large crowd next to the worlds of `jolt`. A world takes the selected backend unless Lua names another with the option `backend` of `physics3d.world`, or C++ hands one of the registry to `Physics3DPlugin::createWorld`. Shapes belong to one backend, since each backend builds its own form of them, so the shapes of a world come from the same backend, through the option `backend` of the functions that make shapes in Lua, or through `Backend3D::createShape` in C++.

```lua
local nodes = require('haylen.nodes')
local physics3d = require('haylen.physics3d')

local nodesWorld = nodes.newWorld()
local crowd = physics3d.world(nodesWorld, {backend = 'acme'})
local walker = physics3d.newCapsule(1.8, 0.3, {backend = 'acme'})
crowd:addBody({type = 'kinematic', shape = walker})
```

```cpp
haylen::physics3d::Physics3DPlugin& physics3d = engine.getService<haylen::physics3d::Physics3DPlugin>();
const std::shared_ptr<haylen::physics3d::Backend3D> acme = physics3d.getBackends().get("acme");
const std::shared_ptr<haylen::physics3d::PhysicsWorld3D> crowd = physics3d.createWorld(*scene.getWorld(), physics3d.getDefaultSettings(), acme);
const std::shared_ptr<const haylen::physics3d::CollisionShape3D> walker = acme->createShape({.geometry = haylen::physics3d::CollisionShape3D::Capsule{.height = 1.8F, .radius = 0.3F}});
```

A backend implements `physics3d::Backend3D`, which makes a `physics3d::Simulation3D` for each world. The world checks every value before it reaches the simulation, keeps the settings, reports the limits and ends the simulation when the world ends, so code that uses a world behaves the same with every backend.

The checks of the world keep every rule that Jolt holds its settings to, so a value that passes them never breaks one. A Debug build compiles the checks of Jolt in too, and a check that fails there is a bug of Haylen: the backend logs `Haylen hit an internal error in its 3D physics` with the expression, the file and the line of the check, and ends the app, so a debugger, a crash report and a fuzzer show where it broke.

### Backends of the plugin contract

A plugin of any language brings a backend through the [plugin contract](../reference/contract.md). The registry `haylen.physics3d.Backends3D` adds a backend under an owner, removes it and finds a backend by its name. A backend that `find` returns is the object of its plugin, or a loan of a backend of the engine, such as `jolt`, so a plugin wraps the built-in backend instead of writing a physics engine of its own. When a backend leaves, because the plugin removes it or its owner ends, the worlds that run on it are removed before it goes.

A backend of the contract implements the interface `haylen.physics3d.Backend3D`. Its `createShape` and `createSoftBodyShape` make the objects `haylen.physics3d.Shape3D` and `haylen.physics3d.SoftBodyShape3D` from the settings of a shape or a template, which the engine checked first, and its `createSimulation` makes the `haylen.physics3d.Simulation3D` of one world with the settings of the world. The simulation offers what `physics3d::Simulation3D` offers in C++: bodies, joints and soft bodies as ids that are never 0, characters and vehicles as the objects `CharacterMotion3D`, `RigidCharacterMotion3D`, `WheeledVehicleMotion3D` and `TrackedVehicleMotion3D`, the contact rules of the world through the object `ContactFilter3D` that the world hands it, and the events of a step, which the world reads once the step ends. Every value crosses only after the world checked it, so the simulation of a plugin never sees a value that the engine refuses.

A shape crosses as its object, which the holder releases. A call borrows the shapes that it takes, and the caller keeps them alive while the callee uses them, which for a body lasts while the body has the shape. The engine keeps the settings of every shape that it made through a backend of a plugin as its geometry, so the queries, the debug drawing and the compounds that change read the geometry without asking the backend.

```cpp
class RelayBackend final : public haylen::physics3d::Backend3DProvider {
  public:
    explicit RelayBackend(haylen::physics3d::Backend3DClient inner) noexcept : Backend3DProvider(this), jolt(inner) {}

    std::string_view getName() noexcept override {
        return "relay";
    }

    haylen::physics3d::PhysicsCapabilities3D getCapabilities() noexcept override {
        return jolt.getCapabilities();
    }

    haylen::physics3d::Simulation3DClient createSimulation(const haylen::physics3d::Simulation3DClient::Settings& settings) override {
        return jolt.createSimulation(settings);
    }

    haylen::physics3d::Shape3DClient createShape(const haylen::physics3d::Backend3DClient::ShapeSettings& settings) override {
        return jolt.createShape(settings);
    }

    haylen::physics3d::SoftBodyShape3DClient createSoftBodyShape(const haylen::physics3d::Backend3DClient::SoftBodyShapeSettings& settings) override {
        return jolt.createSoftBodyShape(settings);
    }

  private:
    haylen::physics3d::Backend3DClient jolt;
};

void RelayPlugin::start(haylen::core::Engine& engine) {
    const auto backends = engine.getClient<haylen::physics3d::Backends3DClient>();
    owner = engine.getClient<haylen::core::LifetimesClient>().create({});
    backend = std::make_unique<RelayBackend>(backends.find("jolt"));
    backends.add(backend->getClient(), owner);
}
```

### Capabilities of a backend

Every backend simulates bodies: it adds and moves them, steps them, pushes them, makes their shapes and reports their contacts. Everything else is a capability, which a backend names in `getCapabilities` and brings with its functions. Jolt names every one. A small solver, such as the [backend of dust](../core/extending.md#a-backend-of-3d-physics) of the guide of plugins, names none and leaves their functions out.

| Capability | What it opens to the app | Functions of `Simulation3D` |
| --- | --- | --- |
| `joints` | Joints, chains, ragdolls, grabbers and the joints of glTF files | `addJoint`, `collectJoints` and the other functions of joints |
| `jointDrives` | Ragdolls that follow a pose, and the axes and the targets of joints | `setTargetRotation`, `setTargetAngularVelocity`, `setJointAxis` and their getters |
| `articulations` | Articulations, with `ignoredPairs` and `shapeQueries` | `getBodyInverseInertia`, `takeBodyForces`, `readJointRows`, `markJointSolved`, `collideContacts` |
| `ignoredPairs` | Bodies that pass through each other, such as the links of an articulation and the sensors of glTF files | `addIgnoredPair`, `removeIgnoredPair` |
| `rayQueries` | Ray casts, ray batches, sight, muffled noises, occluded sounds, grabbers and particles that hit the world | `castRay`, `castRayAll` |
| `shapeQueries` | Shape casts, overlaps, force fields, sight and explosions | `castShape`, `castShapeAll`, `collideShape`, `queryPoint`, `querySphere`, `queryBox` |
| `contactFilter` | Contact listeners and contact rules | `setContactFilter` |
| `characters` | Characters | `createCharacter` |
| `rigidCharacters` | Rigid characters | `createRigidCharacter` |
| `wheeledVehicles` | Vehicles on wheels | `createWheeledVehicle` |
| `trackedVehicles` | Vehicles on tracks | `createTrackedVehicle` |
| `softBodies` | Cloth and other soft bodies with their templates | `addSoftBody` and the other functions of soft bodies, with `createSoftBodyShape` of the backend |
| `buoyancy` | Force fields of the kind `buoyancy` | `applyBuoyancy` |
| `snapshots` | Saved states and state hashes, which rollback needs | `saveState`, `restoreState`, `computeStateHash`, `computeLayoutHash` |
| `mutableCompounds` | Mutable compounds, whose children a body adds, moves and removes | `addChild`, `removeChild`, `setChildTransform`, `getChildCount` |
| `motionLocks` | Bodies whose axes are locked | `getMotionLocks`, `setMotionLocks` |
| `motionQuality` | Fast bodies that never pass through what lies on their way | `getMotionQuality`, `setMotionQuality` |
| `combineRules` | Materials that combine by another rule than their average | `getCombineRule`, `setCombineRule` |
| `originShift` | Worlds that move to a new origin | `shiftOrigin` |
| `debugDrawing` | The debug drawing `physics3d` | `debugDraw` |

An app that asks for a capability that its backend does not name gets the error `unsupported`, such as `The 3D physics backend "dust" simulates no joints.` An option that needs a capability asks for it too, such as `locks` of a body, and a helper of the world fails as it is made and never inside a step. The app asks first with [`physics3d.capabilities`](../lua-api/physics3d.md#physics3dcapabilitiesbackend) or `world.capabilities`, and C++ with `Backend3D::getCapabilities` or `PhysicsWorld3D::getCapabilities`.

The engine compares the functions of a backend with its capabilities. The registry checks those of the backend itself as it is added, and a new world checks those of the simulation that the backend makes for it. A function that is missing for a named capability, or that is there for one without a name, fails with a sentence that names both. In C++, a provider passes `this` to its base class, which leaves out of the table what the class does not override, so a forgotten function shows there too.

A backend with `snapshots` saves what its own steps read, with every setting that the functions of bodies, soft bodies and joints change, since the world cannot tell which of them a solver keeps. The world saves the rest, the shapes of the bodies and the options of characters, and gives them back through `setBodyShape`, `setShape` with the fit `forced` and `configure` before it calls `restoreState`, whose state then takes the place of what those calls changed, such as the bodies that they woke.

A backend may also leave out `getVelocityAt`, which needs no capability, since the world works it out from the velocities and the center of mass of the body.

A body takes the structs of the contract that its backend reads in `next` of `Body3D::Options`, such as the material of a solver of a plugin, which the backend finds in the chain of the options of `addBody`. A struct that the backend does not know is skipped, unless its writer marks it as required, which fails the call with the code `unsupported`, and `jolt` treats every struct that way.

Lua reads what a backend offers with `physics3d.capabilities(backend)` and names one with the option `backend` of `physics3d.world` and of the functions that make shapes, while backends are written in C++ or another language that calls C, since a step runs on the workers of the engine, where Lua never runs.

### Worlds and bodies from plugins

A plugin of any language works with the physics of the app through the services of the [plugin contract](../reference/contract.md). The service `haylen.physics3d.Worlds3D` asks a world what it holds and hears its steps, `haylen.physics3d.Bodies3D` reads, moves and pushes its bodies, and `haylen.physics3d.Shapes3D` makes the shapes that a plugin sweeps and overlaps. They take the words and the order of the services of [2D physics](../2d/physics.md#worlds-and-bodies-from-plugins), in meters, kilograms and newtons.

The function `getOfTree` returns the physics world that the 3D nodes of a scene join, by the key of their tree. A body is named by its world and its handle. The function `findOfNode` returns both for the component `body3d` of a node, and `findNode` returns the node of a body, such as the body that a ray hit. A new component builds its body at the next frame, and until then the handle is 0. The handle of a body that was removed fails with `stale`.

| What a plugin wants | Functions |
| --- | --- |
| Find what lies on a line | `raycast`, `raycastAny`, `raycastAll`, and `raycastBatch` for many rays in one call over views of floats |
| Find what a moving shape meets | `castShape`, `castShapeAny` and `castShapeAll`, with a shape of `Shapes3D.create` |
| Find what an area holds | `overlapShape`, `collideShape`, which also tells how deep the shape reaches, `queryPoint`, `querySphere` and `queryBox` |
| Hear the contacts, hits, sensors, sleep and broken joints | `listen`, which hands over every event of a step in one list |
| Act before or after each step | `addStepHook` with an object of the interface `haylen.physics3d.StepHook3D` |
| Take part in the contacts | `addContactFilter` with an object of the interface `haylen.physics3d.ContactFilter3D` |
| Move and push a body | `setTransform`, `moveTo`, `setLinearVelocity`, `setAngularVelocity`, `applyForce`, `applyImpulse`, `applyTorque` and `applyAngularImpulse` of `Bodies3D` |
| Reach every other property of a body | `Bodies3D.getInstance`, whose object `haylen.core.Types` reads and writes by the names of [`Body3D`](../lua-api/physics3d.md#body3d) |

The filter of a query finds nothing while its `mask` is 0, so a plugin sets it to `UINT32_MAX` for every category. The rotation of a transform is a quaternion of length 1, so a transform without a turn sets its `w` to 1.

This plugin in C lifts every dynamic body around a point. The query writes the bodies into a sink, which may ask and push the world for each one:

```c
typedef struct LiftWave {
    LiftState* state;
    HaylenHandle world;
} LiftWave;

static void liftBody(void* user, const void* item) {
    const LiftWave* wave = (const LiftWave*)user;
    const HaylenPhysics3DSimulation3DBodyEntry* entry = (const HaylenPhysics3DSimulation3DBodyEntry*)item;
    const HaylenPhysics3DBodies3DTable* bodies = (const HaylenPhysics3DBodies3DTable*)wave->state->bodies.table;
    const HaylenVec3 up = {0.0F, 6.0F, 0.0F};
    bool awake = false;
    if (bodies->isAwake(wave->state->bodies.self, wave->world, entry->body, &awake, NULL) == HAYLEN_RESULT_OK && awake) {
        (void)bodies->setLinearVelocity(wave->state->bodies.self, wave->world, entry->body, up, NULL);
    }
}

static HaylenResult liftAround(LiftState* state, uint64_t tree, HaylenVec3 center, float radius, HaylenError* error) {
    const HaylenPhysics3DWorlds3DTable* worlds = (const HaylenPhysics3DWorlds3DTable*)state->worlds.table;
    HaylenPhysics3DSimulation3DQueryFilter filter;
    LiftWave wave = {state, 0};
    const HaylenSink found = {liftBody, &wave};
    HaylenResult result = worlds->getOfTree(state->worlds.self, tree, &wave.world, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    memset(&filter, 0, sizeof filter);
    filter.header.type = HAYLEN_PHYSICS3D_SIMULATION3D_QUERY_FILTER_TYPE;
    filter.mask = UINT32_MAX;
    return worlds->querySphere(state->worlds.self, wave.world, center, radius, &filter, found, error);
}
```

A step hook and a listener run inside a step on the frame thread, and both may call every function of these services, of [`Joints3D` and `Characters3D`](#joints-and-characters-from-plugins) and of [`Vehicles3D` and `Ragdolls3D`](#vehicles-and-ragdolls-from-plugins): they cast rays, push and move bodies and change the gravity. Hooks and listeners run in the order in which they were added, and the events of a step come in the order that the same steps repeat, so a plugin that decides by them alone keeps a game with rollback in step on every device. While the backend itself moves the bodies, such as in a contact filter, the world is half way between two states, so every call on it fails with `invalid` and a sentence that says to use a step hook.

A world that a script makes again with `physics3d.world(world, options)` ends the one before it, with the handles, the hooks and the listeners that a plugin had there. The plugin then asks `getOfTree` again.

### Joints and characters from plugins

The service `haylen.physics3d.Joints3D` joins the bodies of the app. The function `add` takes a world, an owner and the options of the [joint](#joints): its type, the first body, the second body or 0 for the world, and the point in the world where it holds them. A type that turns or slides also takes its `axis`. Every other option may stay zero and then takes its default, such as no limits, no motor and no break force. The owner removes its joints as it ends, and the owner 0 leaves a joint until `remove`.

| What a plugin wants | Functions of `Joints3D` |
| --- | --- |
| Add and remove a joint | `add` and `remove` |
| Find the joints of a body, whoever added them | `listJoints` |
| Let a joint go and hold again | `disable`, `enable` and `isEnabled` |
| Read what a joint does | `getType`, `getBodies`, `getLoad` and `getValue`, such as the angle of a hinge or the length of a rope |
| Drive a joint | `setMotor`, `setLimits`, `setLimitSpring`, `setValue`, `setTargetRotation` and `setTargetAngularVelocity`, and `setAxis` for one axis of a joint of six degrees of freedom |
| Choose when a joint breaks | `setBreakLimits`, where 0 is no limit |
| Hand a joint to a script and take one from it | `getInstance` and `fromInstance`, with the registered type `Joint3D` |

A joint that breaks reaches `Worlds3D.listen` as an event of the kind `jointBreak`, with its handle, its bodies and the load that it held. A number that the type of a joint lacks, such as the length of a hinge, fails with `invalid` and a sentence that names the types that have it.

The service `haylen.physics3d.Characters3D` makes both kinds of [characters](#characters), the one that a plugin steers with `create` and the rigid one that the world throws around with `createRigid`. The steps of the world move them, so a plugin sets only the velocity. The function `getGround` tells where a character stands, `switchShape` lets it crouch and stand up where it fits, and `getBody` gives its body, which a query around the character ignores. Every option of a character counts as it is, so a plugin takes the options from `getDefaultOptions` or `getDefaultRigidOptions` and changes what it needs. A character goes with `release`, with its owner or with its world.

The characters that the scripts and the C++ code of the app made are the same to a plugin. The function `listCharacters` writes every character of a world, `findOfBody` finds the one whose body a ray hit, and `fromInstance` takes the one that a script hands over, as an object of the registered type `Character3D` or `RigidCharacter3D`, which `getInstance` returns for any character. A character has one handle for as long as it lives, however a plugin reached it.

This plugin in C makes a guard who walks east and jumps whenever something stops him. It calls `guardWalk` before each step, such as from a step hook:

```c
static HaylenResult guardMake(GuardState* state, HaylenVec3 position, HaylenError* error) {
    const HaylenPhysics3DShapes3DTable* shapes = (const HaylenPhysics3DShapes3DTable*)state->shapes.table;
    const HaylenPhysics3DCharacters3DTable* characters = (const HaylenPhysics3DCharacters3DTable*)state->characters.table;
    HaylenPhysics3DBackend3DShapeSettings capsule;
    HaylenPhysics3DCharacters3DOptions options;
    HaylenResult result = HAYLEN_RESULT_OK;
    memset(&capsule, 0, sizeof capsule);
    capsule.header.type = HAYLEN_PHYSICS3D_BACKEND3D_SHAPE_SETTINGS_TYPE;
    capsule.kind = HAYLEN_PHYSICS3D_BACKEND3D_SHAPE_KIND_CAPSULE;
    capsule.density = 1000.0F;
    capsule.height = 1.8F;
    capsule.radius = 0.3F;
    characters->getDefaultOptions(state->characters.self, &options);
    options.position = position;
    result = shapes->create(state->shapes.self, state->owner, &capsule, &options.shape, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    return characters->create(state->characters.self, state->world, state->owner, &options, &state->guard, error);
}

static HaylenResult guardWalk(GuardState* state, HaylenError* error) {
    const HaylenPhysics3DCharacters3DTable* characters = (const HaylenPhysics3DCharacters3DTable*)state->characters.table;
    HaylenPhysics3DCharacterMotion3DGround ground;
    HaylenVec3 velocity = {0.0F, 0.0F, 0.0F};
    HaylenResult result = characters->getGround(state->characters.self, state->guard, &ground, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    result = characters->getVelocity(state->characters.self, state->guard, &velocity, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    if (ground.state == HAYLEN_PHYSICS3D_CHARACTER_MOTION3D_GROUND_STATE_ON_GROUND && velocity.x < 0.5F) {
        velocity.y = 5.0F;
    }

    velocity.x = 2.0F;
    return characters->setVelocity(state->characters.self, state->guard, velocity, error);
}
```

### Vehicles and ragdolls from plugins

The service `haylen.physics3d.Vehicles3D` adds and drives [vehicles](#vehicles). A vehicle is known by its world and the body of its chassis, so everything that `Bodies3D` does to a body works on the car too. A plugin reaches every vehicle of a world the same way, whether a plugin, a script, C++ or the component `vehicle3d` of a node made it.

| What a plugin wants | Functions of `Vehicles3D` |
| --- | --- |
| Add a car, a motorcycle or a tank | `getDefaultWheeledOptions` and `addWheeled`, or `getDefaultTrackedOptions` and `addTracked` |
| Take a vehicle out | `remove`, the end of its owner or the end of its world |
| Find the vehicles of the app | `listVehicles` for those of a world and `findOfNode` for the one of a node |
| Drive | `setInput` and `getInput`, whose fields `forward` and `brake` drive both kinds, `right` and `handBrake` those on wheels, and `leftRatio` and `rightRatio` those on tracks |
| Shift a manual gearbox | `setGear` and `getGear` |
| Read what a vehicle does | `getKind`, `getEngineRPM`, `getSteering`, `getWheelCount` and `getWheel`, such as for the smoke of a wheel that slips |
| Hand a vehicle to a script and take one from it | `getInstance` and `fromInstance`, with the registered types `WheeledVehicle3D` and `TrackedVehicle3D` |

Every option of a vehicle counts as it is. So a plugin takes the default options, copies the one wheel, the one differential and the one anti-roll bar that their lists hold for each one that it needs, and changes what differs. The vehicle of a node belongs to its component, so `remove` refuses it with `invalid`, and the input that a plugin gives it stays when the component builds the vehicle again.

This plugin in C gives every car of a world the throttle, whoever made it:

```c
typedef struct RaceState {
    HaylenObject vehicles;
    HaylenHandle world;
    HaylenHandle cars[8];
    uint32_t count;
} RaceState;

static void raceCollect(void* user, const void* item) {
    RaceState* state = (RaceState*)user;
    if (state->count < 8) {
        state->cars[state->count] = ((const HaylenPhysics3DVehicles3DVehicleEntry*)item)->vehicle;
        ++state->count;
    }
}

static HaylenResult raceStart(RaceState* state, HaylenError* error) {
    const HaylenPhysics3DVehicles3DTable* vehicles = (const HaylenPhysics3DVehicles3DTable*)state->vehicles.table;
    const HaylenSink sink = {raceCollect, state};
    HaylenPhysics3DVehicles3DInput input;
    HaylenResult result = HAYLEN_RESULT_OK;
    state->count = 0;
    result = vehicles->listVehicles(state->vehicles.self, state->world, sink, error);
    for (uint32_t index = 0; result == HAYLEN_RESULT_OK && index < state->count; ++index) {
        result = vehicles->getInput(state->vehicles.self, state->world, state->cars[index], &input, error);
        if (result == HAYLEN_RESULT_OK) {
            input.forward = 1.0F;
            result = vehicles->setInput(state->vehicles.self, state->world, state->cars[index], &input, error);
        }
    }

    return result;
}
```

The service `haylen.physics3d.Ragdolls3D` adds and drives [ragdolls](#ragdolls-and-physical-animation). A ragdoll is known by its world and the body of its root part, the one part without another part above it in the skeleton, such as the hips.

| What a plugin wants | Functions of `Ragdolls3D` |
| --- | --- |
| Add a ragdoll | `getDefaultOptions` and `add`, with a skeleton of `haylen.animation3d.Skeletons3D` and a shape for each part |
| Take a ragdoll out | `remove`, the end of its owner or the end of its world |
| Find the ragdolls of the app | `listRagdolls` for those of a world and `findOfBody` for the one that a body belongs to |
| Reach the parts | `getPartCount` and `getPart`, with the bone, the body and the joint of each part |
| Follow an animation and fall from it | `makeKinematic` with `moveToPose`, then `makeDynamic` |
| Hold a pose with motors | `driveToPose` and `setMotorStrength` |
| Read the pose of the fallen body | `readPose`, and `setPose` to place it |
| Let the animator of a node play it | `joinAnimator`, which adds it as a modifier with a name and a weight |
| Hand a ragdoll to a script and take one from it | `getInstance` and `fromInstance`, with the registered type `Ragdoll3D` |

A pose is a data view of 32-bit floats, ten for each bone of the skeleton: the position, the rotation and the scale in the space of its parent bone. The function `getBones` writes the bones in the order of their floats. So a plugin that knows only the body of the arm that its ray hit lets the whole figure fall:

```c
static HaylenResult knock(const HaylenObject* service, HaylenHandle world, HaylenHandle arm, HaylenError* error) {
    const HaylenPhysics3DRagdolls3DTable* ragdolls = (const HaylenPhysics3DRagdolls3DTable*)service->table;
    HaylenHandle figure = 0;
    const HaylenResult result = ragdolls->findOfBody(service->self, world, arm, &figure, error);
    if (result != HAYLEN_RESULT_OK || figure == 0) {
        return result;
    }

    return ragdolls->makeDynamic(service->self, world, figure, error);
}
```

A script receives a vehicle, a character or a ragdoll once it holds the world object of it, from `physics3d.world`, and `nil` before that. The C++ code of an app hands its own to scripts too when it made them with `std::make_shared`.

### Force fields and occlusions of sounds from plugins

The service `haylen.physics3d.ForceFields3D` adds the force fields of `world:addForceField` for plugins, such as water, a magnet or wind, with the regions that water leaves out. A field is known by the handle that `add` returns, and it goes with `remove`, with its owner or with its world.

| What a plugin wants | Functions of `ForceFields3D` |
| --- | --- |
| Add a field | `getDefaultOptions` and `add`, over a sphere of `radius` or a box of `size` |
| Keep water out of a region | The `exclusions` of the options, boxes that lie in the space of a `body` that they move with, or in the world for the body 0 |
| Change a field | `configure`, which takes every option again and wakes the bodies in the field |
| Read a field | `getState`, with its bounds and the count of the bodies that it acts on |

This function of a plugin in C keeps the water that the plugin added out of the hold of a ship, which moves with its hull:

```c
static HaylenResult shipKeepDry(const HaylenObject* service, HaylenHandle sea, HaylenHandle hull, HaylenError* error) {
    const HaylenPhysics3DForceFields3DTable* fields = (const HaylenPhysics3DForceFields3DTable*)service->table;
    const HaylenVec3 size = {200.0F, 40.0F, 200.0F};
    const HaylenVec3 inside = {8.0F, 4.0F, 24.0F};
    HaylenPhysics3DForceFields3DExclusion hold;
    HaylenPhysics3DForceFields3DOptions options;
    memset(&hold, 0, sizeof hold);
    hold.header.type = HAYLEN_PHYSICS3D_FORCE_FIELDS3D_EXCLUSION_TYPE;
    hold.body = hull;
    hold.rotation.w = 1.0F;
    hold.size = inside;
    fields->getDefaultOptions(service->self, &options);
    options.kind = HAYLEN_PHYSICS3D_FORCE_FIELDS3D_KIND_BUOYANCY;
    options.size = size;
    options.exclusions = &hold;
    options.exclusionsCount = 1;
    return fields->configure(service->self, sea, &options, error);
}
```

The service `haylen.physics3d.SoundOcclusions3D` muffles the voices that the bodies of a world hide from the listener, as `world:addSoundOcclusion` does. A plugin adds an occlusion with `add`, hands it the voices of `haylen.audio.Mixer` with `addVoice`, and reads with `getBlocked` how much of a voice is hidden, from 0 to 1. The bodies of `ignore` in its options block nothing, such as the player. A voice that ends leaves by itself, and the voices sound again as they were once the occlusion goes. In an app without the plugin `haylen.audio`, `add` fails with `unsupported`.

## x64 processors

Jolt picks its SIMD instructions when it compiles, so every x64 build of the engine compiles with SSE4.2 and POPCNT, and the entry points of Windows and Linux stop with a clear sentence on a processor without them, as the [support table](../tools/distribution.md#platform-support) describes. ARM processors use Neon, 32-bit ARM uses plain math, and the web uses the SIMD of WebAssembly.
