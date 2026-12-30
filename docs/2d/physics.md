# 🎱 Physics

This guide explains how 2D physics works in Haylen and how to tune it. It is for developers who make things fall, collide, stack, swing on joints or drive on wheels. It covers worlds, bodies, shapes and joints, units and scale, stepping, smooth drawing, threads, sleeping, collisions and queries. It then lists the problems that physics games meet most often, with the option or helper that solves each one, and ends with what each part costs. The [`haylen.physics2d` reference](../lua-api/physics2d.md) lists every function, option, default and error, with an example of each.

## What a world holds

Haylen simulates rigid bodies behind its own API, through a backend that a plugin can replace, as [Backends](#backends) describes. The built-in backend runs Box2D, a physics library, and the numbers of this guide are those of Box2D. Lua uses the module `haylen.physics2d`, and C++ uses the namespace `haylen::physics2d`.

A world is the space where the simulation runs. Every scene owns a [world of nodes](../core/lifecycle.md#the-world-of-a-scene), and [`physics2d.world(scene.world(self))`](../lua-api/physics2d.md#physics2dworldworld-options) gives its physics world, which the scene destroys when it unloads. A world moves only when the app steps it. It holds three kinds of things:

- **Bodies** are the objects that move. A body has a position, a rotation and a velocity. Add one with [`world:addBody`](../lua-api/physics2d.md#worldaddbodyoptions).
- **Shapes** give a body its collision. A body without a shape collides with nothing. Make shapes with [`physics2d.newBox`](../lua-api/physics2d.md#physics2dnewboxsize) and the other `new` functions of the module, and give one to a body with its `shape` option.
- **Joints** connect two bodies of the same world, or one body to the world. Add one with [`world:addJoint`](../lua-api/physics2d.md#worldaddjointtype-first-second-options).

A body has one of three types:

| Type | How it moves | Use it for |
| --- | --- | --- |
| `'static'` | It never moves and has no mass. | Floors, walls and terrain. |
| `'kinematic'` | It moves only by the velocity the app gives it. It pushes dynamic bodies, and they never push it back. | Moving platforms, doors and elevators. |
| `'dynamic'` | It responds to gravity, forces, contacts and joints. | Crates, balls, characters and debris. |

A shape is a box, a circle, a capsule, a polygon, a segment, a chain or a compound. A shape is a value: it never changes once it is made, and it belongs to no body. So one box serves every crate of a level, and making a thousand crates makes one shape. A polygon splits itself into convex pieces when it is made, so a concave outline costs nothing more when many bodies share it.

The body holds everything else about its collision. Its material is its density, its friction, its restitution (how much it bounces) and its rolling resistance. Its collision filter decides what it collides with. Its sensor flag makes it detect others without colliding, and its switches decide which events it raises. Bodies that share a shape keep their own settings, so a rubber ball and a stone ball can share one circle.

A compound joins other shapes into one, each child at its own place and angle, such as the bed and the two wheels of a cart. A child can take its own material, filter and sensor flag, so a ship can have a heavy hull, a light mast and a sensor that warns of rocks ahead. The children count from 1 in the order of the list, and ray hits, contacts and sensor events name the child they met by that number. The method [`body:addChild`](../lua-api/physics2d.md#bodyaddchildshape-options) adds a child to a body while the game runs, such as a plank that the player nails to a raft, and `body:removeChild` takes one away.

A joint holds two bodies together, or one body to the world when it has no second body, with the same words as the joints of 3D, in one of these ways:

- A hinge, `'hinge'`, such as a door or a wheel axle.
- A slider, `'slider'`, such as a piston or an elevator.
- A spring or a rope, `'distance'`.
- A fixed joint, `'fixed'`, which glues the bodies.
- A wheel on a suspension, `'wheel'`.
- A pull toward a target, `'target'`, such as a body dragged by a finger.
- A motor, `'motor'`, which drives one body toward a place next to the other.
- A filter, `'filter'`, which only keeps the two bodies from colliding.

A joint takes its points, its axis, its limits, its `motor` and its `spring` as options, and a motor drives at a velocity or toward a position, as the [reference](../lua-api/physics2d.md#joint2d) lists. The `friction` of a hinge or a slider holds it beside the spring of its motor, such as a lamp arm that springs back slowly, the elbow of a puppet or a drawer that stays where it was left. A joint to the world needs no static body to hang from, so a lamp hangs from the ceiling with `world:addJoint('hinge', lamp, nil, {point = {0, -200}})`.

```lua
local physics2d = require('haylen.physics2d')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

scene.push({
    enter = function(self)
        self.world = physics2d.world(scene.world(self), {interpolate = true})
        local ground = self.world:addBody({type = 'static', shape = physics2d.newChain({{-800, 300}, {800, 300}})})
        self.crate = self.world:addBody({position = {0, 0}, shape = physics2d.newBox({48, 48}), density = 2, friction = 0.4})
        self.camera = graphics2d.newCamera()
    end,
    fixedUpdate = function(self, step)
        self.world:step(step)
    end,
    render = function(self)
        local position = self.crate:renderTransform()
        graphics2d.beginWorld(self.camera)
        graphics2d.drawRect({position.x - 24, position.y - 24, 48, 48}, '#FFC08040')
    end,
})
```

This example shares one shape between many crates and builds a cart from a compound whose sensor child finds what lands in it:

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
local crate = physics2d.newBox({24, 24})
for index = 1, 10 do
    world:addBody({position = {index * 30, -200}, shape = crate})
end

local wheel = physics2d.newCircle(12)
local cart = world:addBody({position = {150, 0}, shape = physics2d.newCompound({
    {shape = physics2d.newBox({120, 16})},
    {shape = wheel, position = {-45, 14}, friction = 1},
    {shape = wheel, position = {45, 14}, friction = 1},
    {shape = physics2d.newBox({110, 40}), position = {0, -28}, sensor = true},
})})

world:on('sensorBegin', function(event)
    if event.sensor == cart and event.sensorShape == 4 then
        print('A crate fell into the cart.')
    end
end)
```

### How long things live

Body and joint handles keep their world alive, while shapes belong to no world. A world goes away once no Lua value of the app refers to it, to one of its handles or to one of its helpers. The method [`world:destroy`](../lua-api/physics2d.md#worlddestroy) ends a world at once, before that. Its bodies, joints and helpers end with it, its handles fail with a clear error, and the physics drawing stops showing it. Use it when the app builds a new world in place of an old one, such as when a level starts over.

Some helpers own bodies or act in every step: vehicles, characters, grabbers, force fields, terrains and fluids. The world keeps each one until its `remove`, until the body that it depends on ends or until the world ends, so a helper acts whether or not the app holds it. Keep a helper in a variable only to change it or to end it early. A vehicle depends on its chassis and a character on its body, and the [senses](#senses-of-agents) of a body depend on that body. A helper that ends takes with it what it added, and its `valid` turns `false`.

```lua
local physics2d = require('haylen.physics2d')
local scene = require('haylen.scene')

scene.push({
    enter = function(self)
        self.world = physics2d.world(scene.world(self))
        -- The world keeps the wind, so it blows until the scene goes.
        self.world:addForceField({kind = 'directional', size = {800, 600}, strength = 300})
    end,
    fixedUpdate = function(self, step)
        self.world:step(step)
    end,
})
```

### Moving a body to another world

A body can move to another world with [`body:moveToWorld`](../lua-api/physics2d.md#bodymovetoworldworld). The engine rebuilds the body in the new world with its state, its shape, its settings and its data. Then it removes the body in the first world, together with its joints. From the next step the body obeys the world it landed in. Use this for an object that passes a portal, or that leaves one level for another.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')
local scene = require('haylen.scene')

scene.push({
    load = function(self)
        -- The moon has a world of nodes of its own, which the scene holds until it unloads.
        local planet = physics2d.world(scene.world(self), {gravity = {0, 980}})
        local moon = physics2d.world(nodes.newWorld({owner = self}), {gravity = {0, 160}})
        local shot = planet:addBody({position = {0, 0}, linearVelocity = {300, 0}, shape = physics2d.newCircle(6)})
        -- The handle of the first world is no longer valid, so keep the one that comes back.
        shot = shot:moveToWorld(moon)
    end,
})
```

### Bodies made of nodes

A game built of [2D nodes](nodes.md) gives a node a body with the `body2d` component, so no code copies the place of each body to its sprites every frame. The 2D tree of a world, [`nodes2d.tree(world)`](../lua-api/nodes2d.md#nodes2dtreeworld), builds its bodies in the physics world of the same world. Each component builds a body where its node stands, from the shape, material, filter, sensor flag and events of its properties. The shape is a circle, a box, a capsule, a segment, a polygon or a chain in the space of the node, and the filter names the categories of `haylen.json`.

The type of the body decides who leads. A dynamic body moves its node after the scenes updated, such as a crate that falls with the sprites under its node. A kinematic body moves to its node over each frame, so a platform that a tween slides by its node pushes and carries what stands on it. A static body stays where it was built. The property `sync` turns the first two around: `'body'` lets a kinematic body that the app drives by its velocity carry its node, and `'node'` lets a dynamic body follow a node that a hand drags while it still pushes what it meets.

A platform that carries things moves its node once per fixed step, in the `fixedUpdate` hook or with a tween whose `timeSource` is `'fixedStep'`. On a fast display, a step covers the way of one frame or of two. So a node that moves once per frame gives its body an uneven speed, and what stands on the body jerks along.

The body of a node that is off leaves the simulation, so it neither moves nor is hit. Once the node turns on again, the body stands where its node stands and starts at rest.

A game respawns such a body by the place of its node: a place or a turn that the app gives the node of a dynamic body teleports the body there and wakes it. The body keeps its velocities, so a respawn that starts at rest also sets them to zero. A move of the parent of the node leaves the body where it is. What the app does not write stays with the body, so a new `position` keeps its turn. The place that a body gives its node never comes back to the body, so a node that nobody writes never moves one.

The place counts before the next step of the world. So a match that rolls back writes the whole `position` of the node before it steps the world, and the steps that it plays again move the body as they did the first time. The properties `x` and `y` alone keep the other coordinate where the node shows it, which lies between two steps in a world that interpolates and differs from player to player.

Only the nodes of the bodies that the last step moved are placed, once more when a body falls asleep, so a level of resting crates costs nothing to keep in place and allocates nothing. In a world that interpolates, the node of a dynamic body takes the blended place between the last two steps. A change of a property builds the body again where its node stands, and [`physics2d.body(component)`](../lua-api/physics2d.md#physics2dbodycomponent) returns the body that a component built, or `nil` while it waits:

```lua
local graphics2d = require('haylen.graphics2d')
local input = require('haylen.input')
local nodes2d = require('haylen.nodes2d')
local physics2d = require('haylen.physics2d')
local scene = require('haylen.scene')

scene.push({
    enter = function(self)
        self.camera = graphics2d.newCamera()
        self.world = physics2d.world(scene.world(self), {interpolate = true})
        self.world:addBody({type = 'static', shape = physics2d.newBox({1600, 40}), position = {0, 320}})
        self.tree = nodes2d.tree(scene.world(self))
        local crate = self.tree:add({name = 'crate', y = 0})
        self.crate = crate:addComponent('body2d', {size = {48, 48}, density = 2})
    end,
    fixedUpdate = function(self, step)
        self.world:step(step)
    end,
    update = function(self)
        local body = physics2d.body(self.crate)
        if body and input.pressed('jump') then
            body:applyImpulse({0, -body.mass * 600})
        end
    end,
    render = function(self)
        graphics2d.beginWorld(self.camera)
        self.tree:draw()
    end,
})
```

A node hears what its body touches through [`physics2d.bodyEvents(component)`](../lua-api/physics2d.md#physics2dbodyeventscomponent), which hands every listener the node of the other body, so a coin that a player collects or a door that a crate opens needs no table from bodies to nodes:

```lua
physics2d.bodyEvents(coin):on('sensorBegin', function(event)
    if event.node == player then
        coin.node:destroy()
    end
end, {owner = self})
```

## Units and scale

Positions, sizes and velocities are in world units. These are the units of the camera and of sprites, with y pointing down. Angles are in radians.

Box2D works in meters, kilograms and seconds. Each world converts between world units and meters with its `pixelsPerMeter` scale, which is 64 by default. So a box 64 units wide is one meter wide. Every value that the API takes or returns stays in world units and kilograms. So the same numbers give the same motion at every scale.

| Quantity | Unit | Example |
| --- | --- | --- |
| Position, size, distance | World units | A box of `physics2d.newBox({64, 64})` is 64 units wide. |
| Velocity, speed limits and thresholds | World units per second | The world option `maxLinearSpeed`, and `contactPushSpeed`, `restitutionThreshold`, `hitThreshold` and `sleepVelocity`. |
| Angle, angular velocity | Radians, and radians per second | A `rotation` of `math.pi` turns a body upside down. |
| Density | Kilograms per square meter | The mass of a body is its density times the area of its shape in square meters. |
| Mass | Kilograms | The property `body.mass`. |
| Force, `maxForce`, `breakForce`, `joint.force` | Kilograms times units per second squared | The call `body:applyForce({0, -body.mass * 600})` pushes a body upward at 600 units per second squared. |
| Linear impulse | Kilograms times units per second | The call `body:applyImpulse({body.mass * 100, 0})` adds 100 units per second to the horizontal velocity. |
| Rotational inertia | Kilograms times squared units | The `body.inertia` of a disc of radius `r` is `body.mass * r * r / 2`. |
| Torque, `maxTorque`, `breakTorque`, `joint.torque` | Kilograms times squared units per second squared | The call `body:applyTorque(body.inertia * 3)` speeds the spin up by 3 radians per second every second. |
| Angular impulse | Kilograms times squared units per second | The call `body:applyAngularImpulse(body.inertia * 2)` adds 2 radians per second to the spin at once. |

So `body:applyForce({0, -body.mass * 980})` holds a body up against the default gravity at any scale.

### Choosing the scale

The scale matters for the solver, the part of Box2D that resolves contacts and joints. Box2D works best when moving bodies are between 0.1 and 10 meters across. Its tolerances are fixed in meters: it tells two points apart only when they are more than 0.005 meters apart. Its speed limit is 400 meters per second. Its default thresholds for bounces and hits are 1 meter per second.

A body much smaller than a tenth of a meter collides poorly. A body of many meters moves like a slow giant. At the default 64 units per meter, moving bodies should be between about 6 and 640 units across. A character of 48 to 128 units is ideal.

If your sprites are much smaller or larger, pick the scale that makes your characters about one or two meters tall. For example, a game of 16-pixel tiles works well at 32 units per meter. The scale also changes how heavy a body is, because density is per square meter. It also changes the default speeds of the world, which follow the scale.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

-- A game of 16-pixel tiles, whose hero of 24 units stands about 0.75 meters tall.
local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld, {pixelsPerMeter = 32})
local hero = world:addBody({position = {0, 0}, locks = {rotation = true}, shape = physics2d.newCapsule({0, -6}, {0, 6}, 6)})
print(world.maxLinearSpeed) -- 12800.0, which is 400 meters per second at this scale.
```

## Stepping

A world advances only when [`world:step(seconds)`](../lua-api/physics2d.md#worldstepdeltaseconds) runs. Call it in the `fixedUpdate` callback of a scene. The engine calls `fixedUpdate` at the fixed rate of `fixedRate` in `haylen.json`, 60 times per second by default, with the same step length every time.

A fixed step keeps the simulation stable, and it makes the simulation repeat exactly, while the frame rate of the display changes. One frame may run zero, one or several fixed steps. So input that `update` reads reaches the simulation through the state of the scene. The [character example](../lua-api/physics2d.md#worldaddcharacteroptions) of the reference keeps a jump this way until the next fixed step.

### What one step does

One step does this, in order:

1. It releases the `data` of the bodies removed since the last step.
2. The step hooks of Lua of the phase `'before'` run.
3. Tile collisions take the tiles that changed since the last step, and vehicles and force fields apply their forces.
4. Box2D advances the bodies in the sub-steps of the world, on its threads.
5. Joints loaded beyond their break limits break.
6. A world that interpolates records where its bodies moved.
7. Fluids move their particles and push the bodies they hit, and the sights and hearings of agents look and listen.
8. The step hooks of Lua of the phase `'after'` run.
9. The event callbacks of the world run for the contacts, hits, sensor overlaps and broken joints of the step, and then those of the senses.

All of these helpers act through the step hooks of the world. So they run in every step without a call from the app.

### Step hooks

The method [`world:addStepHook`](../lua-api/physics2d.md#worldaddstephookphase-hook-options) gives the world a function of the app for each step. A hook of `'before'` pushes bodies ahead of the move, and a hook of `'after'` reads where they landed. It lasts until its owner ends, such as the scene that added it, and it runs once for each step and never once for each body, so it fits a handful of bodies or a single call that moves a whole list.

```lua
world:addStepHook('before', function(seconds)
    rocket:applyForce({0, -rocket.mass * 900})
end, {owner = self})
```

### Sub-steps

Box2D solves each step in several sub-steps, 4 by default. It finds contacts only once per step. More sub-steps make stacks, ragdolls, chains and suspensions stiffer, and they settle faster. The cost grows with them. The physics benchmark steps a pyramid of 820 boxes in 0.27 milliseconds with 2 sub-steps, 0.36 with 4 and 0.54 with 8.

Box2D also caps how stiff contacts and joints can be. Contacts reach at most an eighth of the sub-step rate, and joints a quarter of it. So at 60 steps per second with 4 sub-steps, contacts reach at most 30 hertz and joints 60 hertz. Stiffer settings need more sub-steps. The property `world.subSteps` changes them while the world runs.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld, {subSteps = 8})
-- A calm scene goes back to the default and saves the work.
world.subSteps = 4
```

### Smooth drawing between fixed steps

A display that refreshes 120 or 144 times per second shows several frames for each fixed step of 60. A display at 50 frames per second skips steps. So bodies drawn where they are move in uneven jumps.

Interpolation fixes this. A world created with `interpolate = true` records the transforms of the last two steps of every body that moved. It then draws each body between them, by the interpolation of the frame that [`haylen.interpolation()`](../lua-api/haylen.md#hayleninterpolation) returns. Read one body with [`body:renderTransform()`](../lua-api/physics2d.md#bodyrendertransform), which returns its blended `x`, `y` and `rotation`. Read thousands of bodies into a float buffer in one call with [`world:readTransforms(bodies, buffer, 1, {interpolated = true})`](../lua-api/physics2d.md#worldreadtransformsbodies-buffer-first-options), whose bodies are a list of the world that [`world:newBodyList`](../lua-api/physics2d.md#worldnewbodylistbodies) makes and the engine reads in place.

Slow motion needs interpolation on every display. The time scale never changes the length of a step, since steps of one length are what makes a simulation repeat exactly. So at a scale of `0.2`, a world of 60 steps per second steps 12 times in a second, and bodies drawn where they are move 12 times in it. With interpolation they glide between those steps.

Interpolated bodies show up to one fixed step behind the simulation, which nobody notices at 60 steps per second. A body that a teleport placed shows where it is, so a respawn never slides across the screen. Interpolation has a small cost. Reading the interpolated transforms of 5000 bodies takes 0.043 milliseconds, against 0.026 without. Recording them also costs a little in each step. So a world that draws only static or slow bodies leaves interpolation off.

```lua
local collections = require('haylen.collections')
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')
local physics2d = require('haylen.physics2d')
local scene = require('haylen.scene')

local world, ground, bodies, transforms, batch

scene.push({
    enter = function(self)
        world = physics2d.world(scene.world(self), {interpolate = true})
        ground = world:addBody({type = 'static', position = {960, 1060}, shape = physics2d.newBox({1920, 40})})
        bodies = world:newBodyList()
        for index = 1, 1000 do
            bodies:add(world:addBody({position = {math.random(100, 1800), math.random(-3000, 0)}, shape = physics2d.newBox({16, 16})}))
        end
        transforms = collections.newFloatBuffer(#bodies * 3)
        batch = graphics2d.newSpriteBatch(graphics.whiteTexture())
        batch:resize(#bodies, {width = 16, height = 16, color = '#FFB07040'})
    end,
    fixedUpdate = function(self, step)
        world:step(step)
    end,
    update = function(self, dt)
        world:readTransforms(bodies, transforms, 1, {interpolated = true})
        batch:writeFields(transforms, {'x', 'y', 'rotation'})
    end,
    render = function(self)
        graphics2d.beginScreen()
        batch:draw()
    end,
})
```

## Threads

Box2D splits a step into tasks, such as finding contacts, or solving the constraints of one color of the graph of contacts. The engine runs those tasks on its job system through the private class `StepTasks2D`. Box2D makes at most one task for each thread of the world, and the tasks share the work in small blocks, so a slow core never holds the others up. The workers of the task pool take the tasks as they come. The thread that steps runs every task that no worker took yet. So a step never waits behind other work queued on the pool, such as a navigation mesh that builds in the background.

A world steps on the number of threads of its `threads` option. The default is the number of workers of the job system, but at most 4, because the solver gains little from more workers and slow cores hold it back. A world uses at most 32 threads, whatever it asks for. It uses its threads only while at least 1000 of its bodies are awake. Below that, waking the workers costs more than they save. So a world of a few hundred bodies steps on the frame thread at no extra cost. The physics benchmark [measures both limits](#tuning-the-threads) on any machine. The web build has one thread, so every world there steps on one thread and `world.threads` reads 1.

Threads never change the result. Box2D solves in the same order on any number of threads. So a world steps to the same positions and velocities, bit for bit, on one thread or on eight. The method [`world:stateHash()`](../lua-api/physics2d.md#worldstatehash) hashes the whole world, every body and every joint, and returns the same number for both. It also checks that a replay matches its recording. The physics benchmark steps a pile of 4000 falling boxes in 2.12 milliseconds on one thread, 1.75 on two, 1.53 on four and 1.52 on eight.

Fluids run their passes with `JobSystem::parallelFor`, and ray batches spread their rays the same way, whatever the threads of the world.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

-- Two worlds with the same bodies step to the same state on one thread and on four.
local function run(threads)
    local nodesWorld = nodes.newWorld()
    local world = physics2d.world(nodesWorld, {threads = threads})
    for index = 1, 50 do
        world:addBody({position = {index * 3, -index * 20}, shape = physics2d.newBox({10, 10})})
    end
    for _ = 1, 120 do
        world:step(1 / 60)
    end
    return world:stateHash()
end

print(run(1) == run(4)) -- true
```

## Determinism

The same steps give the same world to the bit on every platform as well: Windows, macOS, Linux, the Apple devices, Android and the web, on x64 and arm64. So the hash of `world:stateHash()` is one number that a Mac and an Android phone of the same match agree on. The players of a game with rollback or lockstep send each other their inputs only and compare that number now and then to find out whether their worlds drifted apart.

Box2D is deterministic across platforms by design. It brings its own sine, cosine and arc tangent instead of those of the C library, and its build never fuses a multiplication and an addition into one rounding, the same rule that the engine and the apps compile with. The engine code that feeds the steps of a world, such as vehicles, force fields, characters, fluids, senses and the shapes of bodies, computes its angles with `math::Math::sin`, `cos` and `atan2` of the engine for the same reason. A test of the engine steps one scene of stacks, a chain, a car, crates in water and a body that drops through a platform, and holds its one hash, which the engine tests and the GPU tests check on each platform they run on.

A game keeps the same rule in its own code. It builds the bodies, shapes and joints of a world in the same order on every device, and it takes the angles of what it feeds the world, such as the direction of a throw, from `m.sin`, `m.cos` and `m.atan2` of [`haylen.math`](../lua-api/math.md), whose results match everywhere, never from the `math` library of Lua, whose last bit depends on the system.

```lua
local m = require('haylen.math')

local angle = 0.6
-- The same push on every device, so the worlds of a match stay equal.
crate:applyImpulse({m.cos(angle) * 400, m.sin(angle) * -400})
```

## Snapshots and rollback

A world joins the [snapshots](../lua-api/snapshots.md) of a simulation as one of its parts. The snapshots save the world before each step, and a restore takes it back to the start of that step. A game that rolls back uses this when the input of another player arrives a few steps late: it restores the step of that input, applies it and plays the steps up to the present again, and the world reaches the very state it would have reached with the input on time.

```lua
local snapshots = require('haylen.snapshots')

snapshots.add('physics2d', world)

local function stepOnce(step)
    snapshots.save(step)
    world:step(1 / 60)
end

local function rollBack(from, present)
    snapshots.restore(from)
    snapshots.setResimulating(true)
    for step = from, present - 1 do
        stepOnce(step)
    end
    snapshots.setResimulating(false)
end
```

A state holds everything that the steps of the world read. So a game goes back over whatever happened since the save, such as a player who crouched, a crate that turned to ice or a door that locked:

- Every body with its place, its velocities, its sleep and every setting, such as its type, its shape, its mass, its material, its filter, its sensor flag and its events, and the time that it still drops through one-way platforms.
- Every joint with its settings, its motors and its targets, and the contacts between the bodies, in the order in which the solver takes them, with the impulses that the solver starts the next step from.
- The settings and the contact rules of the world.
- Every helper with its settings and what it keeps: characters with their shape, their ground and their slope, vehicles with their input, force fields with every setting that their setters change, fluids with their particles, and grabbers with the body they hold.

The bodies, the parts, the contacts and the joints come from the snapshot API of Box2D itself, which writes the whole world into one block of memory and reads it back in place, so the handles of bodies and joints stay valid. A state shares the shapes of the bodies, which never change once they are made, instead of copying them. A restore needs the same bodies, joints and helpers that the world held when it saved, made in the same order. A body added or removed or a joint that broke since the save makes it fail with a sentence that says so, and the world stays as it was, while a fluid may hold another count of particles. A save writes into the memory that its state kept from an earlier save, Box2D included, and a restore reads the state back into the memory that the world already holds, so a game that saves in every step and rolls back often allocates nothing once its states and its world grew. Only a body whose shape or material changed since the save builds its parts again.

## Sleeping

Bodies that touch, or that a joint connects, form an island. An island falls asleep once every body in it has moved slower than its sleep threshold for half a second. Sleeping bodies cost nothing. The physics benchmark steps a settled pile of 4000 boxes in less than a thousandth of a millisecond while it sleeps, and in about 1.6 milliseconds with sleeping off.

A sleeping body wakes in these cases:

- An awake body touches it.
- A force, an impulse or a velocity reaches it.
- One of its joints changes.
- The app puts it somewhere else, or gives it another gravity scale, other locks, another mass or another material.
- The body that it rests on or hangs from goes, moves away, lands on it or takes another material.
- The gravity or the contact rules of the world change.
- The app writes `body.awake = true` or calls [`world:wakeAll()`](../lua-api/physics2d.md#worldwakeall).

A body that the app places again where it stands sleeps on, with everything around it.

The sleep threshold is 0.05 meters per second by default, which is 3.2 units per second at the default scale. The body option `sleepVelocity` changes it for one body. A body that should never sleep sets `sleepEnabled = false`, such as a player character driven by forces. Setting `world.sleepEnabled = false` keeps every body of the world awake, for a level that must keep moving.

Force fields never wake a body when they push it. Fluid particles wake a body only when they change its speed by more than 0.05 meters per second. So crates that float in still water fall asleep. When a rule of your game changes something the world cannot see, such as what a [contact listener](#contact-listeners) decides, call `world:wakeAll()`.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
-- The player is driven by forces, so it must never fall asleep.
local player = world:addBody({sleepEnabled = false, shape = physics2d.newCapsule({0, -16}, {0, 16}, 12)})
-- A slow crate falls asleep only below 1 unit per second.
local crate = world:addBody({position = {100, 0}, sleepVelocity = 1, shape = physics2d.newBox({32, 32})})
world:wakeAll()
print(crate.awake, world.activeBodyCount)
```

## Collisions and events

### Events

A world reports what happened in a step through events that the app listens to with `world:on(event, listener, {owner})`, which returns a `Connection`, as every object of the engine does. The listeners run inside `world:step()`, after Box2D has advanced the bodies, and end with their owner.

| Event | When it is raised |
| --- | --- |
| `contactBegin` | Two solid bodies start touching. |
| `contactPersist` | Two solid bodies keep touching, in every step after the first, for a body with `persistEvents` on. |
| `contactEnd` | Two solid bodies stop touching. |
| `hit` | Two solid bodies hit each other faster than the hit threshold of the world. |
| `sensorBegin` | A body starts to overlap a sensor, a body or a child of a compound that detects others and never collides. |
| `sensorEnd` | A body stops overlapping a sensor. |
| `bodyWake` | A body with `sleepEvents` on wakes. |
| `bodySleep` | A body with `sleepEvents` on falls asleep. |
| `jointBreak` | A step broke a joint because its load passed its break limit. |

Each body has switches for its events: `contactEvents`, `hitEvents` and `sensorEvents`, which start on, and `persistEvents` and `sleepEvents`, which start off. The event `contactPersist` suits a pressure plate that reads the weight on it, and `bodySleep` tells when a pile came to rest. A body that sleeps keeps its contacts and raises no `contactPersist` until it wakes. Bodies that nobody listens to, such as debris, turn them off, which also saves the cost of the events reaching Lua. When a body has a compound shape, each event also names the child that touched, so a cart knows whether a crate hit its wheel or landed in its bed. The [reference](../lua-api/physics2d.md#contacts-and-events) lists the arguments of each event.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
local coin = world:addBody({type = 'static', position = {200, 0}, shape = physics2d.newCircle(10), sensor = true})
coin.data = {kind = 'coin'}

world:on('sensorBegin', function(event)
    local sensor = event.sensor
    if sensor.data and sensor.data.kind == 'coin' then
        print('Coin taken.')
        sensor:remove()
    end
end)
world:on('hit', function(contact)
    print('Impact at ' .. math.floor(contact.speed) .. ' units per second.')
end)
```

### Reading events in one call

A listener costs one call from the engine into Lua for every event. A pile of thousands of bodies can make thousands of hits in one step, so a game that only counts hits or plays a sound for each one reads them all at once instead. After `world:step()`, the functions `world:readContactBegins(list)`, `world:readContactPersists(list)`, `world:readContactEnds(list)`, `world:readHits(list)`, `world:readSensorBegins(list)` and `world:readSensorEnds(list)` fill a list that the app keeps with one table for each event of the step and return the count of events. Each table of a contact holds `firstData` and `secondData`, the `data` of the two bodies, and the numbers of the contact, and each table of a sensor holds `sensorData` and `visitorData`. The list keeps its tables from one read to the next, so a step whose events fit the tables that the list already holds allocates nothing. The list may hold tables past the count from an earlier step, so a loop runs from 1 to the count. Both ways read the same events, and listeners still suit a handful of events that each start their own code.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
local hits = {}
local hardHits = 0

local function step(dt)
    world:step(dt)
    for index = 1, world:readHits(hits) do
        if hits[index].speed > 200 then
            hardHits = hardHits + 1
        end
    end
end
```

The C++ API reads the same lists without a copy: `PhysicsWorld2D::getContactBegins`, `getContactEnds`, `getContactHits`, `getSensorBegins` and `getSensorEnds` return the events of the last step in lists that the world reuses from step to step. The Lua benchmark of `haylen engine bench --suite lua` steps a pile of 4000 boxes with hits heard through the `hit` event and then read with `readHits`, and prints the time of a step with its events in each way. The test `STR-002` of the test project counts the hits of its toys this way.

### What a contact tells

Every contact tells what happened in the step that solved it. The tables of the `contactBegin` and `hit` events, and the list of [`body:contacts()`](../lua-api/physics2d.md#bodycontacts), hold these facts, as the [contact tables](../lua-api/physics2d.md#contact-tables) list:

- **The points** where the bodies touch. A circle on a floor touches at one point, and a box lying flat at two. Each point has the distance between the surfaces, which is negative while they overlap.
- **The normal**, a direction from the first body toward the second. It tells the side each body was hit from, such as whether a character landed on an enemy or ran into it.
- **The approach speed**, how fast the bodies closed in along the normal before the step solved them. It tells how hard an impact was, so it suits damage, sounds and shaking. It is about 0 for bodies at rest.
- **The impulses** of each point along the normal and along the surface in the last sub-step. Their sum along the normal divided by the time of a sub-step is the force that presses the bodies together, and for a body at rest it is its weight. So a pressure plate, a scale or a crate that crushes what lies under it can read it. How fast a crate slides along the floor at a point is `second:velocityAt(point) - first:velocityAt(point)`.
- **The children** that touch, `firstShape` and `secondShape`, which name a child of each compound by its number, or are `nil` for a body whose shape is not a compound.

Box2D finds the manifold of a contact, its points and normal, before it solves the step. The engine reads the contact as the step left it, with its impulses and approach speeds. A hit whose contact is gone by the time the app reads it keeps the point and normal of the hit, and a new contact whose shapes are gone has no points. In C++ the struct `physics2d::ContactEvent2D` holds the same values, with its points in `physics2d::ContactPoint2D`, in the events of the world and in `Body2D::getContacts`, with the words that `physics3d::ContactEvent3D` uses. The test project shows contacts in `PHY-064`.

### Who collides with whom

Every body has a category, a mask and a group, and a child of a compound may have its own. Two bodies collide when the category of each one shares a bit with the mask of the other. A shared group overrides both: bodies with the same positive group always collide, and bodies with the same negative group never do. The parts of a ragdoll or a vehicle share a negative group, so they never hit each other. The [reference](../lua-api/physics2d.md#collision-filtering) states the rule exactly.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local kWorld, kPlayer, kShots = 1, 2, 4
local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
local hero = world:addBody({shape = physics2d.newBox({24, 40}), category = kPlayer, mask = kWorld})
-- The shots of the player hit the walls but pass through the player.
local shot = world:addBody({position = {30, 0}, linearVelocity = {900, 0}, bullet = true, shape = physics2d.newCircle(3), category = kShots, mask = kWorld})
```

### The section of haylen.json

The `physics2d` section of `haylen.json` gives every world of the app its defaults and names its collision categories. Its keys are the options of [`physics2d.world`](../lua-api/physics2d.md#physics2dworldworld-options) and `categories`, a list of up to 32 names in the order of their bits. The options of `physics2d.world` still change one world. The engine reads the section before any Lua runs and refuses an unknown key or a value out of its range with a sentence that names the key, such as `physics2d.subSteps`. The options `category` and `mask` then take the names, so the filters of the example above read as words.

```json
{
    "physics2d": {
        "gravity": [0, 1200],
        "subSteps": 8,
        "categories": ["world", "player", "shots"]
    }
}
```

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
local hero = world:addBody({shape = physics2d.newBox({24, 40}), category = 'player', mask = 'world'})
local shot = world:addBody({position = {30, 0}, linearVelocity = {900, 0}, bullet = true, shape = physics2d.newCircle(3), category = 'shots', mask = 'world'})
print(physics2d.category('shots')) -- 4
```

### Rules for contacts

Filters decide for each body alone. Rules decide for pairs: a ghost that passes through walls but still lands on the ground, or a player that slides on ice while crates keep their grip. The property `world.contactRules` holds such rules as data, pairs of categories or groups that never touch and the friction and the restitution of the contacts between categories, so a script sets them without a listener of C++ and the world reads them on the threads of its steps. The names in the example are categories that `physics2d.categories` of `haylen.json` lists, here `["player", "ghost", "walls", "ice"]`. The [reference](../lua-api/physics2d.md#contact-rules) lists every key.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local world = physics2d.world(nodes.newWorld())
world.contactRules = {
    ignore = {{first = 'ghost', second = 'walls'}},
    materials = {{first = 'player', second = 'ice', friction = 0.02}, {first = 'ice', restitution = 0}},
}
```

## Finding bodies

Besides events, the app can ask the world what lies somewhere. These questions never change the world, and they all take the same filter.

| You want to | Use |
| --- | --- |
| Find the bodies under a point, around a circle or in a rectangle | [`world:queryPoint`](../lua-api/physics2d.md#worldquerypointpoint-filter), `world:queryCircle` and `world:queryRect` |
| Find the bodies that a shape overlaps, such as the swing of a sword | [`world:overlapShape`](../lua-api/physics2d.md#worldoverlapshapeshape-position-options) |
| Select bodies with a tap or a click, with a margin for a finger | [`world:pick`](../lua-api/physics2d.md#worldpickpoint-options) |
| Find what a ray hits first, or every hit along it | [`world:raycast`](../lua-api/physics2d.md#worldraycastray-filter) and `world:raycastAll` |
| Check whether a guard sees the player | [`world:raycastAny`](../lua-api/physics2d.md#worldraycastanyray-filter), which stops at the first hit it finds |
| Move a shape along a path and find what it hits | [`world:castShape`](../lua-api/physics2d.md#worldcastshapeshape-position-motion-options), `world:castShapeAny` and `world:castShapeAll` |
| Bounce a laser between mirrors, or spread a cone of vision | `world:bounceRay` and `world:rayFan` |
| Cast thousands of rays at once, such as the sensors of many agents | [`world:raycastBatch`](../lua-api/physics2d.md#worldraycastbatchbatch-filter) with a `RayBatch2D` |
| Draw the aim of a throw that matches the real flight | [`world:predictPath`](../lua-api/physics2d.md#worldpredictpathposition-velocity-options) |
| See the rays while you tune them | `world.debugRays` and `world:debugDrawRays` |

### Rays

A ray cast takes a [`Ray2D`](../lua-api/math.md#ray2d) of `haylen.math`: a start point, a direction of length one and a length. Make one with `m.ray2d(origin, direction, length)`, which scales the direction for you, or with `m.ray2dBetween(from, to)`, which runs from one point to the other. A ray without a length has no end and reaches every body of the world. Hits report how far along the ray they lie, so the same ray serves a short probe at the feet of a character and a sniper shot across the level.

### Filters

Every body has a category, a bit of a whole number of 32 bits, so a world has up to 32 categories. A query finds a part of a body when the category of the part shares a bit with the `mask` of the query. The mask of the body and its group do not matter to a query, so a ray that looks for walls finds them whether or not the walls collide with the ray's owner. Three more keys complete the filter:

- `sensors = true` finds sensors too. Without it, every query and cast passes through them, so a trigger zone never blocks a shot or the sight of a guard.
- `ignore` names a body, or a list of bodies, that the query never finds, such as the character that casts the ray from inside its own shape.
- `accept`, for casts alone, is a function that sees each hit in order from the start and takes it or skips it, so a bullet can pass through glass or a ragdoll can look past its own limbs.

In C++, the same filter is the struct `physics2d::PhysicsQueryFilter2D`, with the fields `mask`, `sensors`, `ignore` and `accept`.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')
local m = require('haylen.math')

local kWalls, kGlass = 1, 2
local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld, {gravity = {0, 0}})
local hero = world:addBody({position = {0, 0}, shape = physics2d.newCircle(16)})
local glass = world:addBody({type = 'static', position = {150, 0}, shape = physics2d.newBox({10, 200}), category = kGlass})
local wall = world:addBody({type = 'static', position = {300, 0}, shape = physics2d.newBox({20, 400}), category = kWalls})
local zone = world:addBody({type = 'static', position = {220, 0}, shape = physics2d.newBox({60, 100}), sensor = true})

local ray = m.ray2d({0, 0}, {1, 0}, 600)
local hit = world:raycast(ray, {ignore = hero})
local solid = world:raycast(ray, {mask = kWalls, ignore = hero})
local trigger = world:raycast(ray, {sensors = true, ignore = hero, accept = function(candidate)
    return candidate.body ~= glass
end})
print(hit.body == glass, solid.body == wall, trigger.body == zone)
```

### Lists without garbage

Queries return bodies, each one once, however many parts of a body the area holds. Ray casts and shape casts return hit tables with the point, the normal, the distance, the fraction, the body and the number of the child they met. A query that returns a list takes the table to fill as the key `results` of its filter or its options, which it fills from the first entry and clears past the end, so a query in every frame reuses one list.

### Batches of rays

A `RayBatch2D` holds many rays and the closest hit of each. The method `world:raycastBatch` casts them all at once on the workers of the job system of the world, and the rays and hits move in and out of the batch through float buffers in one call each. So a thousand lidar beams cost one Lua call to write, one to cast and one to read. A batch takes the filter of the queries without `accept`, since the workers cannot call Lua. The function `world:raycastBatchAsync` casts the batch while the frames go on and resolves a promise with the batch once every ray is cast. Until then the batch takes no change, and a change to the world, such as the next step, first finishes the casts of the batch, so a batch never sees the world in the middle of a change.

## Senses of agents

The sights and hearings of 2D worlds work in world units and turn with their bodies. The method `body:addSight` or `body:addHearing` gives a body a sense, which works until its `remove`, or until its body or its world ends. While its body is not enabled, it sees and hears nothing, so what it knew counts as lost. A [`Sight2D`](../lua-api/physics2d.md#sight2d) looks along `forward` in the space of its body, positive x by default, and sees the bodies whose category shares a bit with its `mask` and whose middle lies in its cone with a clear line, and a [`Hearing2D`](../lua-api/physics2d.md#hearing2d) hears the noises of [`world:reportNoise`](../lua-api/physics2d.md#worldreportnoiseposition-options). The records they publish into their [perception](../core/ai.md#perception) hold `Vec2` positions. The method [`sight:debugDraw`](../lua-api/physics2d.md#sightdebugdraworder) draws the cone, its range and a line to each body in view on the current canvas, with lines that keep their width at any zoom.

```lua
local graphics2d = require('haylen.graphics2d')
local physics2d = require('haylen.physics2d')
local scene = require('haylen.scene')

local camera = graphics2d.newCamera()
local world, guard, sight

scene.push({
    enter = function(self)
        world = physics2d.world(scene.world(self), {gravity = {0, 0}})
        guard = world:addBody({type = 'kinematic', position = {100, 100}, shape = physics2d.newCircle(12)})
        sight = guard:addSight({angle = math.rad(90), range = 250, mask = 2})
    end,
    fixedUpdate = function(self, dt)
        world:step(dt)
    end,
    render = function(self)
        graphics2d.beginWorld(camera)
        sight:debugDraw({layer = 10})
    end,
})
```

## Helpers

The engine builds common game objects on top of bodies and joints. Each helper runs in C++, so it costs no Lua call per body.

| Helper | What it makes | Test |
| --- | --- | --- |
| [`world:addRope`](../lua-api/physics2d.md#worldaddropeoptions) and `world:addBridge` | A chain of segments, pinned or hung from bodies, and a bridge of planks. | `PHY-005`, `PHY-006` |
| [`world:addRagdoll`](../lua-api/physics2d.md#worldaddragdolloptions) | A human figure of eleven parts with the angle limits of real joints. | `PHY-007` |
| [`world:addVehicle`](../lua-api/physics2d.md#worldaddvehicleoptions) | A car seen from the side, on two wheels with springy suspension. | `PHY-008` |
| [`world:addTopDownVehicle`](../lua-api/physics2d.md#worldaddtopdownvehicleoptions) | A car seen from above, which grips, drifts and skids. | `PHY-028` |
| [`world:addCharacter`](../lua-api/physics2d.md#worldaddcharacteroptions) | A character that walks on slopes, steps up stairs and rides platforms. | `PHY-021` |
| [`world:addRigidCharacter`](../lua-api/physics2d.md#worldaddrigidcharacteroptions) | A character that is a dynamic body, which explosions and crates throw around. | `PHY-070` |
| [`world:addGrabber`](../lua-api/physics2d.md#worldaddgrabberoptions) | A hand that drags bodies with a mouse or a finger. | `PHY-027` |
| [`world:addForceField`](../lua-api/physics2d.md#worldaddforcefieldoptions) | An area with wind, a magnet, a planet or water. | `PHY-048` to `PHY-051` |
| [`world:addSoundOcclusion`](../lua-api/physics2d.md#worldaddsoundocclusionoptions) | Rays that muffle the voices that walls hide from the listener, as [occlusion from physics](../audio/spatial.md#occlusion-from-physics) shows. | `PHY-069` |
| [`world:explode`](../lua-api/physics2d.md#worldexplodeoptions) | A blast that pushes bodies away from a point. | `PHY-009` |
| [`world:addTerrain`](../lua-api/physics2d.md#worldaddterrainoptions) | Ground that bombs and tools carve and fill. | `PHY-010` |
| [`physics2d.fracture`](../lua-api/physics2d.md#physics2dfracturebody-options) | Pieces of a body that breaks where it was hit. | `PHY-011` |
| [`world:addFluid`](../lua-api/physics2d.md#worldaddfluidoptions) | A liquid of particles where crates float or sink. | `PHY-012` |

Materials also have two built-in behaviors. A body or a child of a compound with a `oneWay` direction is a [one-way platform](../lua-api/physics2d.md#one-way-platforms). One with a `tangentSpeed` is a [conveyor belt](../lua-api/physics2d.md#conveyors) (`PHY-014`).

## Common problems and their solutions

Physics games meet the same problems again and again. Each problem below names the option or helper that solves it. The [test project](../../samples/tests/README.md) shows each one in the test that the table names, most of them with the problem and the solution side by side.

| Problem | Solution | Test |
| --- | --- | --- |
| [Fast bodies pass through walls](#fast-bodies-pass-through-walls) | The world option `continuous`, the body options `bullet` and `continuousThreshold`, and `maxLinearSpeed` | `PHY-019`, `PHY-067` |
| [Bodies catch on the joints between tiles](#bodies-catch-on-the-joints-between-tiles) | Chains, and the merged collision of Tiled maps | `PHY-020`, `TLD-013` |
| [Platforms to jump through and drop through](#platforms-to-jump-through-and-drop-through) | The body option `oneWay` and `dropThrough` | `PHY-013` |
| [Characters on slopes and steps](#characters-on-slopes-and-steps) | The character of `world:addCharacter` | `PHY-021` |
| [Moving platforms that drop their loads](#moving-platforms-that-drop-their-loads) | `body:moveTo` on a kinematic body | `PHY-022` |
| [Fast falls onto thin platforms](#fast-falls-onto-thin-platforms) | Continuous collision, `bullet` and `maxLinearSpeed` | `PHY-019` |
| [Joints that stretch or explode](#joints-that-stretch-or-explode) | Sub-steps, mass ratios, the length limit of ropes and break limits | `PHY-023`, `PHY-030` |
| [Stacks that jitter and bodies that fly apart](#stacks-that-jitter-and-bodies-that-fly-apart) | Sub-steps, `contactSpring` and `contactPushSpeed` | `PHY-024` |
| [Motion that stutters](#motion-that-stutters) | The world option `interpolate` | `PHY-025` |
| [Small bounces and floods of hit events](#small-bounces-and-floods-of-hit-events) | `restitutionThreshold`, `hitThreshold` and the event switches | `PHY-026` |
| [Dragging bodies with a mouse or a finger](#dragging-bodies-with-a-mouse-or-a-finger) | The grabber of `world:addGrabber` | `PHY-027` |
| [Ragdolls that get stuck](#ragdolls-that-get-stuck) | The `stiffness` of `world:addRagdoll` | `PHY-007`, `PHY-027` |
| [Vehicles that flip](#vehicles-that-flip) | `world:addVehicle` and `world:addTopDownVehicle` | `PHY-008`, `PHY-028` |
| [Tall bodies that tip over](#tall-bodies-that-tip-over) | The body property `centerOfMass` | `PHY-029` |
| [Bodies held on one line](#bodies-held-on-one-line) | The body option `locks` | `PHY-067` |
| [Balls that roll forever](#balls-that-roll-forever) | The body option `rollingResistance` | `PHY-036` |
| [Wind, magnets, planets and water](#wind-magnets-planets-and-water) | Force fields | `PHY-048` to `PHY-051`, `PHY-067` |
| [Aiming throws](#aiming-throws) | `world:predictPath` | `PHY-035` |
| [Picking thin or small bodies](#picking-thin-or-small-bodies) | The `radius` of `world:pick` and the `pickRadius` of a grabber | `PHY-027` |
| [Liquids](#liquids) | The fluid of `world:addFluid` | `PHY-012` |

### Fast bodies pass through walls

A body that moves farther in one step than a wall is thick can end the step on the far side of the wall. This is called tunneling.

The world option `continuous` is on by default. It sweeps every fast dynamic body against static shapes along its path. So balls, characters and debris stop at thin walls, floors and terrain. The sweep skips dynamic and kinematic shapes. A projectile reaches those with the body option `bullet = true`. A bullet sweeps against every body, so it stops at a thin moving door or a thin dynamic plank. Each bullet costs a sweep, which [`world:stats()`](../lua-api/physics2d.md#worldstats) reports as `continuousTime`. So give `bullet` only to small fast bodies, such as arrows and bullets.

The sweep runs only for a body that moves far enough in one step to risk passing through a surface. The body option `continuousThreshold` sets how far, as a share of the distance at which the body could pass through, 0.5 by default. A lower value, such as 0.1, also sweeps a slower body, which keeps a small coin from sinking into a thin floor. It costs a sweep in more steps. Static sensors catch fast bodies too. A fast body that crosses a static sensor within one step still raises its begin event, and its end event follows. A bullet does the same with the sensors of moving bodies.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
local coin = world:addBody({position = {0, -400}, linearVelocity = {0, 3000}, continuousThreshold = 0.1, shape = physics2d.newCircle(4)})
```

Other settings help too. More sub-steps make contacts stiffer, so a fast heavy body does not push into a wall or a pile. A higher `fixedRate` in `haylen.json` shortens how far a body moves between two steps. The world option `maxLinearSpeed` caps the speed of every body, 400 meters per second by default. A body asked to go faster moves at the cap. A lower cap keeps everything within what continuous collision catches well.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld, {gravity = {0, 0}, continuous = true, maxLinearSpeed = 20000})
local arrow = world:addBody({position = {0, 0}, linearVelocity = {6000, 0}, bullet = true, shape = physics2d.newBox({24, 4})})
```

### Bodies catch on the joints between tiles

A box that slides over a floor made of separate boxes or segments can stop dead at the seams, or hop. At a seam, its contact can point sideways into the next box, even when the surfaces line up exactly. These are called ghost collisions.

A chain of segments, made with [`physics2d.newChain`](../lua-api/physics2d.md#physics2dnewchainpoints-options), solves this. A chain knows the neighbors of each segment and smooths the contacts at its joints. So bodies slide along floors, walls and slopes without catching. An open chain collides along every segment between the points it lists: the world extends its first and last segments with the points that smooth the contacts at its ends. A loop closes an outline.

Tiled maps get this for free. The collision that [`world:addTileCollision`](tiled.md#collision) builds from a map merges the solid shapes of touching tiles into chain loops around each solid region. So a level of square and sloped tiles behaves like one smooth outline. Round shapes help too: a character made of a capsule or a circle rides over a small step where a box would catch.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
-- One chain instead of one box per tile, listed from left to right so bodies stand on top of it.
local floor = world:addBody({type = 'static', shape = physics2d.newChain({{0, 400}, {320, 400}, {448, 336}, {800, 336}})})
```

### Platforms to jump through and drop through

A one-way platform lets bodies jump through it from below and land on it from above. Make one with the body option `oneWay = {0, -1}`, the direction that its open side faces in the space of its body.

A contact with the platform holds only while it leans at most 60 degrees from that direction. So bodies also pass the platform from its sides. A body lands only when it was outside the platform at the start of the step, or at most 0.02 meters inside it. So a jump that rises halfway into a platform falls back under it, instead of popping up on top. A body that the platform held in the last step keeps standing on it, however deep a fast landing took it, while the solver pushes it out. So a character that lands from a high jump stays on the platform. A character follows the same rules.

To fall through the platform a body stands on, call [`body:dropThrough(seconds)`](../lua-api/physics2d.md#bodydropthroughseconds) or [`character:dropThrough(seconds)`](../lua-api/physics2d.md#characterdropthroughseconds). The body passes every platform for 0.2 seconds by default, and then until it leaves the platform it is inside. So it lands on the next platform below. Tiled objects and tile shapes whose `oneWay` property is `true` become such platforms.

Box2D recycles a contact between shapes that barely moved against each other since the last step, and a recycled contact skips the check of the platform. So a body with a one-way part never recycles its contacts, and its platforms decide about every body in every step, including one that stands still and then drops through.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
local ledge = world:addBody({type = 'static', position = {0, 0}, shape = physics2d.newBox({200, 8}), oneWay = {0, -1}})
local crate = world:addBody({position = {-60, -40}, locks = {rotation = true}, shape = physics2d.newBox({24, 24})})
local hero = world:addCharacter({shape = physics2d.newCapsule({0, -12}, {0, 12}, 12), position = {60, -40}})
-- Called when the player presses down while standing on the ledge.
crate:dropThrough()
hero:dropThrough()
```

### Characters on slopes and steps

A dynamic body with friction makes a poor character:

- On a slope, its friction must be high to keep it from sliding down while it stands still. Then it sticks to walls and drags on the ground.
- It leaves the ground at every crest and bounces down slopes.
- It needs a jump for every small step.
- The solver pushes it around when crates press on it.

The method [`world:addCharacter`](../lua-api/physics2d.md#worldaddcharacteroptions) makes a kinematic `Character2D` instead, with the words of the 3D character. It is an upright capsule, or a circle, that moves by the distance the app asks for and slides along what it hits. It stands still on slopes up to `maxSlopeAngle` and walks up them at full speed. It steps onto ledges up to `stepHeight`. It sticks to the floor over crests and down slopes within `floorDistance`. At the edge of a platform it stands as long as its round bottom rests on the edge, and it walks over gaps thinner than its feet. A lift takes it along in the same step, so its feet never sink into the lift or float over it. It stops at walls and ceilings, jumps up through one-way platforms and lands on them, and pushes crates with at most its `strength`.

The app keeps the velocity. In each fixed step it adds gravity, clips the velocity with `character:clip`, moves with `character:move` and clips again. The properties `onGround`, `onWall` and `onCeiling` and the method `character:ground()` tell what the character touched. The reference shows the whole loop.

A shape that stands above its origin puts the feet of the character at its position. So a hero crouches with `character:switchShape` and a lower capsule over the same origin, and its feet stay where they are. The method answers `false` and changes nothing where the new shape has no room, such as under the ceiling of a low passage, so the hero stays low until it walks out.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
local standing = physics2d.newCapsule({0, -42}, {0, -14}, 14)
local crouched = physics2d.newCapsule({0, -18}, {0, -14}, 14)
local hero = world:addCharacter({shape = standing, maxSlopeAngle = math.rad(45), stepHeight = 20, floorDistance = 10})
hero:switchShape(crouched)
print(hero:switchShape(standing)) -- true, since nothing hangs over the hero.
```

A hero that the world should throw around, such as one that an explosion lifts, a crate pushes or a current carries, is a [`RigidCharacter2D`](../lua-api/physics2d.md#rigidcharacter2d) of `world:addRigidCharacter` instead. It is a dynamic body that never turns over. The app sets its velocity, the solver does the rest, and it tells the ground under it with the same words. It climbs no steps and leaves the floor over a crest, so a hero of a platformer usually stays a `Character2D`.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local world = physics2d.world(nodes.newWorld())
local floor = world:addBody({type = 'static', position = {0, 100}, shape = physics2d.newBox({800, 40})})
local hero = world:addRigidCharacter({shape = physics2d.newCapsule({0, -44}, {0, -12}, 12), position = {0, 70}})
for _ = 1, 30 do
    world:step(1 / 60)
end
print(hero.onGround, hero:ground().body == floor) -- true true
```

### Moving platforms that drop their loads

A platform moved by a teleport, with `body:setTransform` or by writing its `x` and `y`, shoves aside what it lands in and leaves the bodies on it behind. A teleport has no velocity, so friction cannot carry anything along.

A kinematic platform that moves by velocity carries bodies. The method [`body:moveTo(position, rotation)`](../lua-api/physics2d.md#bodymovetoposition-rotation-seconds) gives it the velocity that reaches the target in one fixed step. So a platform that follows a path, a tween or an animation calls it once per fixed step, with the next position, before `world:step()`. The velocity stays until something changes it. A call with the place the platform already holds stops it.

Characters ride the body they stand on by following the point under their feet. The field `velocity` of `character:ground()` tells the speed of that point. A jump from a moving platform adds it to its own speed.

```lua
local physics2d = require('haylen.physics2d')
local haylen = require('haylen')
local scene = require('haylen.scene')

local world, lift

scene.push({
    enter = function(self)
        world = physics2d.world(scene.world(self))
        lift = world:addBody({type = 'kinematic', position = {0, 300}, shape = physics2d.newBox({160, 16})})
    end,
    fixedUpdate = function(self, step)
        local time = haylen.elapsed() + step
        lift:moveTo({0, 300 - (math.sin(time) + 1) * 150})
        world:step(step)
    end,
})
```

### Fast falls onto thin platforms

A body that falls a long way gets fast enough to cross a thin platform within one step. Continuous collision, on by default, catches it on static platforms. One-way platforms land fast bodies wherever they reach them. A moving platform is kinematic, and continuous collision skips kinematic shapes. So bodies that fall fast onto moving platforms set `bullet = true`. The world option `maxLinearSpeed` caps the speed of every fall. A cap near the fastest speed the game needs keeps falls within reach of the sweeps.

### Joints that stretch or explode

A chain of many bodies stretches under a heavy load, because the solver cannot hold every joint exactly within one step. A heavy body hung from light ones stretches it most. These settings help:

- More sub-steps make joints stiffer.
- Keep the masses of joined bodies within about ten to one of each other. Then the solver stays accurate. So a heavy lamp hangs from a few strong links rather than many light ones.
- A rope made with [`world:addRope`](../lua-api/physics2d.md#worldaddropeoptions) adds a slack distance joint between its two ends, unless `limitLength` is `false`. It holds a load a hundred times heavier than a segment at the length of the rope. The limit holds only while the rope is whole. In the next step after a link is cut, breaks or loses its segment, the limit goes too, and the pieces fall apart.
- Each joint holds itself together with its `constraintSpring`, 60 hertz with a damping of 2 by default. Lower values make a joint soft on purpose, like rubber.
- A joint that lets go and holds again, such as the hook of a crane or a rope that a hero lets go of, sets `enabled` instead of being made again, as [letting go and holding again](../lua-api/physics2d.md#letting-go-and-holding-again) shows.
- A joint that should give way under a load breaks at `breakForce` or `breakTorque`, instead of tearing its bodies apart. The event `jointBreak` of the world reports it, as [breaking joints](../lua-api/physics2d.md#breaking-joints) shows.

Joints explode when they fight each other or fight the contacts. Two joints that pin a body at different points do this, and so do bodies held inside each other. So let joined bodies keep their own space, or keep `collideConnected` off, which is the default.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld, {subSteps = 8})
local anvil = world:addBody({position = {0, 400}, shape = physics2d.newCircle(24), density = 40})
local chain = world:addRope({from = {0, 0}, to = {0, 380}, segments = 20, pinStart = true, endBody = anvil, limitLength = true})
```

### Stacks that jitter and bodies that fly apart

Contacts act as soft springs. The option `contactSpring` holds their `frequency`, 30 hertz by default, and their `damping`, a ratio of 10 by default. Together they decide how fast overlapping shapes separate, but never faster than `contactPushSpeed`, 3 meters per second by default.

Bodies spawned inside each other, or squeezed by a heavy load, fly apart when the push is strong. A lower `contactPushSpeed` separates them gently. Spawning bodies apart avoids the problem. A tall stack that sways or jitters settles with more sub-steps, which also allow a stiffer `contactSpring`. Once a stack settles, sleeping stops it entirely.

Box2D also recycles the contacts of shapes that moved less than about 5 centimeters or 11 degrees against each other since their last update, which keeps resting stacks still and saves most of the cost of the contacts. A recycled contact keeps its points, and a new friction, restitution, rolling resistance or tangent speed of one of its shapes reaches it in the next step all the same.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld, {subSteps = 8, contactSpring = {frequency = 40}, contactPushSpeed = 120})
```

### Motion that stutters

Bodies that move in uneven jumps on a fast display, or that shake while the camera follows them, are drawn where the last fixed step left them. A world created with `interpolate = true` draws them between their last two steps, as [smooth drawing between fixed steps](#smooth-drawing-between-fixed-steps) describes. A camera that follows a body should follow its interpolated position too.

### Small bounces and floods of hit events

A bouncy ball at rest keeps bouncing a little, and every tiny bounce of a pile raises `hit`. Two thresholds of the world control this:

- Impacts slower than `restitutionThreshold`, 1 meter per second by default, never bounce. Raise it to stop the small bounces. Lower it to let slow balls with full restitution bounce.
- Impacts slower than `hitThreshold`, 1 meter per second by default, raise no `hit` event. A game that plays impact sounds raises it to the speed of an impact you can hear.

Bodies that should stay quiet, such as debris, particles and decorations, turn off `contactEvents`, `hitEvents` and `sensorEvents`. This also saves the cost of the events reaching Lua. A contact raises its events when either body has the switch on. So turn the switch off on both sides of the contacts that should stay quiet.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld, {restitutionThreshold = 96, hitThreshold = 300})
local pebble = world:addBody({position = {0, 0}, shape = physics2d.newCircle(4), contactEvents = false, hitEvents = false})
```

### Dragging bodies with a mouse or a finger

A target joint pulls one body toward the pointer with a force sized for that one body. So a heavy chain or a ragdoll held by one hand barely moves, while a pebble flies off.

The helper [`world:addGrabber`](../lua-api/physics2d.md#worldaddgrabberoptions) solves this. It takes the dynamic body nearest to the pointer within its `pickRadius`, and holds it by the point it took. It pulls with a soft spring whose force is `strength` times the weight of the held body and of everything joined to it. So one hand of a ragdoll drags the whole figure, and a chain follows as well as a coin. A finger covers more than one point, so a pick radius the size of a fingertip finds thin and small bodies near the touch.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')
local input = require('haylen.input')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
local hand = world:addGrabber({pickRadius = 24, strength = 30})

-- Called every frame with the pointer in world units.
local function drag(x, y)
    if input.mousePressed() then
        hand:grab({x, y})
    elseif input.mouseReleased() then
        hand:release()
    end
    hand:moveTo({x, y})
end
```

### Ragdolls that get stuck

A limp ragdoll folds into the corners of stairs and around the edges of steps. Its limbs catch on geometry while the rest of the figure is dragged on.

A ragdoll made with [`world:addRagdoll`](../lua-api/physics2d.md#worldaddragdolloptions) resists bending with `stiffness`. Each joint gets a motor sized from the weight of the limb below it, so the same stiffness holds a small and a large figure alike, at any scale. Its capsule shapes slide over edges where boxes would catch. The angle limits of real joints keep its poses natural.

Figures that should collide with each other take a negative `group` each, because parts that share a negative group never collide. A grabber drags a figure by one hand over a step instead of tearing that hand off.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
local first = world:addRagdoll({position = {0, 0}, stiffness = 0.3, group = -1})
local second = world:addRagdoll({position = {200, 0}, stiffness = 0.3, group = -2})
```

### Vehicles that flip

A car built from a box and two motorized wheels flips easily. Its center of mass sits in the middle of the box, high above the axles. A motor with a large fixed torque spins the wheels up at once, which lifts the nose.

The vehicle of [`world:addVehicle`](../lua-api/physics2d.md#worldaddvehicleoptions) avoids this:

- It puts the center of mass at the height of the axles.
- It sizes the torque of its motors from its mass and the `acceleration` it should have. So the throttle speeds it up evenly, up to `topSpeed`.
- It couples the springs of its axles with `antiRoll`, which keeps the chassis level when it speeds up and brakes.
- Its wheels use `fastRotation`. Box2D otherwise limits every body to 45 degrees of rotation per step, which caps the speed of small fast wheels.
- In the air, the throttle turns the chassis with `airControl`, so a player can land on the wheels.
- The `brake` holds the wheels with the deceleration of `brakeAcceleration`.

A car seen from above is [`world:addTopDownVehicle`](../lua-api/physics2d.md#worldaddtopdownvehicleoptions), in a world without gravity. Its tires grip sideways up to `grip`, so it drifts when a turn asks for more. The hand brake keeps only `handBrakeGrip` of the rear grip. The steering lock shrinks as the speed grows.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')
local scene = require('haylen.scene')

scene.push({
    load = function(self)
        local world = physics2d.world(scene.world(self))
        local buggy = world:addVehicle({position = {0, 200}, drive = 'all', acceleration = 700, topSpeed = 1100, antiRoll = 0.6, airControl = 5})
        local space = physics2d.world(nodes.newWorld({owner = self}), {gravity = {0, 0}})
        local racer = space:addTopDownVehicle({grip = 1600, handBrakeGrip = 0.2, drive = 'rear'})
    end,
})
```

### Tall bodies that tip over

A body's center of mass is where its shape puts it, usually in its middle. A tall block with its center of mass high falls over at a small push. Write the body property [`centerOfMass`](../lua-api/physics2d.md#body2d-properties) to move it low in the body, like the keel of a boat. The block then rocks back upright. The method `body:resetMass()` puts the center of mass back where the shapes put it.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
local buoy = world:addBody({position = {0, 0}, shape = physics2d.newBox({30, 120})})
-- Low in the body, 50 units below its middle, so it stands back up.
buoy.centerOfMass = {0, 50}
```

### Bodies held on one line

A piston, a sliding door or a bead on a wire moves along one line, and a turnstile only turns. A joint to the world holds such a body, but the body option `locks` does it without a joint. A body locked along the x axis of the world keeps its x whatever pushes it, and still falls and bounces along y. A body locked in rotation keeps its angle, which keeps characters upright. The locks are a property too, so a crate can freeze in place along one axis and move again later.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
local elevator = world:addBody({position = {0, 0}, locks = {x = true, rotation = true}, shape = physics2d.newBox({120, 16})})
local hero = world:addBody({position = {200, 0}, locks = {rotation = true}, shape = physics2d.newCapsule({0, -20}, {0, 20}, 12)})
elevator.locks = {x = true, y = true, rotation = true} -- The elevator stops where it is.
```

### Balls that roll forever

Friction stops a body that slides. A ball rolls without sliding, so on a flat floor it rolls on until something hits it. Rolling resistance slows round shapes that roll.

A contact takes the larger `rollingResistance` of its two bodies. So grass that slows every ball sets it on the ground, and a heavy ball that rolls less sets it on the ball. A ball with a rolling resistance of 0.3 stops from 300 units per second within a few seconds. The cannon wheels of `PHY-036` roll with resistance.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
local lawn = world:addBody({type = 'static', position = {0, 300}, shape = physics2d.newBox({2000, 40}), rollingResistance = 0.2})
```

### Wind, magnets, planets and water

A force applied from Lua to every body in an area costs one call per body per step. A force field of [`world:addForceField`](../lua-api/physics2d.md#worldaddforcefieldoptions) does the same work in C++, before every step:

- A `'radial'` field pulls toward its center, or pushes away with a negative strength. Use it for magnets, attractors and planets.
- A `'directional'` field pushes one way. Use it for wind and jets.
- A `'vortex'` field swirls.
- A `'buoyancy'` field is water. It floats each shape by the area it has under the surface. So bodies lighter than the water float with the right share under it, and heavier ones sink.
- A `'wind'` field is air. It pushes each shape by the size it shows the wind and by how fast the air passes it, so a light board flies away while an iron ball of the same size barely moves, and a body that already moves with the wind feels little of it. Its `lift` turns part of the push across the wind, so tilted plates and leaves sail and flags flutter. A shape that is very light for the area it shows the wind shakes, as the [reference](../lua-api/physics2d.md#worldaddforcefieldoptions) explains.

The strength is an acceleration, the same for every body, unless `acceleration` is `false`, which pushes light bodies further. A field can fade with distance, with a `'linear'` falloff or an `'inverseSquare'` one, which works like gravity. Drags slow bodies toward a `flow`, for currents and air resistance. A field never wakes the bodies it pushes, so floating bodies fall asleep. The `exclusions` of a field are rectangles that it never reaches, such as the dry hold of a boat, which moves with the boat, or a wall that shelters what stands behind it from the wind.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
local pool = world:addForceField({kind = 'buoyancy', position = {0, 300}, size = {800, 200}, density = 1.2, linearDrag = 1})
local fan = world:addForceField({kind = 'directional', position = {-600, 0}, size = {300, 600}, strength = 900, direction = {1, 0}})
local breeze = world:addForceField({kind = 'wind', position = {600, 0}, size = {800, 600}, strength = 400, direction = {1, 0}, lift = 0.5})
```

### Aiming throws

A trajectory drawn with the formula of a parabola misses where the body really lands. The solver integrates gravity, damping and the speed limit in sub-steps, and the formula does not.

The method [`world:predictPath(position, velocity, options)`](../lua-api/physics2d.md#worldpredictpathposition-velocity-options) follows the same integration as the solver, with the gravity scale and the damping of the thrown body. It sweeps a circle of the body's radius through the world. It returns the points the throw passes and the shape it would hit. So the aim of a slingshot matches the real throw.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
local points, hit = world:predictPath({-400, 200}, {600, -700}, {radius = 8})
print(#points, hit and hit.point)
```

### Picking thin or small bodies

A tap or a click finds a body only when the point lies inside its shape. That misses a thin rope or a small coin under a finger. The options of [`world:pick(point, options)`](../lua-api/physics2d.md#worldpickpoint-options) take a `radius` in world units, and a radius in design coordinates divided by the zoom of the camera keeps the reach of a finger the same at every zoom. The pick then finds the shapes within that distance of the point too, nearest first, with the shapes that contain the point before the others. A grabber takes the same radius, as `pickRadius`. Every test that drags bodies uses it.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')
local graphics2d = require('haylen.graphics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
local camera = graphics2d.newCamera()
local x, y = camera:screenToWorld(400, 300)
local picked = world:pick({x, y}, {radius = 16 / camera.zoom.x})
print(#picked)
```

### Liquids

A liquid made of circle bodies costs a body and its contacts per drop, and its drops never hold together. A fluid of [`world:addFluid`](../lua-api/physics2d.md#worldaddfluidoptions) keeps its particles outside Box2D, in flat arrays that a spatial hash sorts every step. It spreads its passes over the job system.

How a fluid behaves:

- Every step pushes apart the particles that came closer than the spacing of the liquid, in a few density passes. So the liquid keeps its volume under its own weight, like water.
- The passes move a particle at most 3 meters per second. So a body that falls in squeezes the liquid for a moment instead of throwing it everywhere.
- The particles collide with the shapes of the world along their path over the step. So walls thinner than a particle hold the liquid at any speed and step length.
- The particles push the dynamic bodies they hit, so crates float or sink by their density. A body takes those pushes only until it moves away from the particles as fast as they came at it. So a crate far lighter than the liquid floats still instead of bouncing off it, and a slow push only raises the surface by what it displaces.
- More `iterations` compress a deep liquid less. More `viscosity` calms it sooner.
- The method [`fluid:draw`](../lua-api/physics2d.md#fluiddrawoptions) draws the particles as metaballs, straight from the arrays.

A fluid costs about as much as the step of a few thousand boxes. A tank of 1800 particles with six crates steps in 0.57 milliseconds, 4000 particles in 1.0 and 8000 in 1.45. The property `fluid.stepTime` tells what a fluid takes in your scene.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
local tank = world:addBody({type = 'static', shape = physics2d.newChain({{-300, -400}, {-300, 200}, {300, 200}, {300, -400}})})
local water = world:addFluid({maxParticles = 3000})
water:fill({-280, -200, 560, 200})
```

## Performance

The cost of a world grows with what is awake and touching:

- The step costs in proportion to the awake bodies and their contacts and joints. Sleeping bodies cost nothing, so letting bodies sleep is the largest saving there is.
- Sub-steps multiply the cost of solving. Contacts are found once per step.
- Threads shorten the step of a world of more than 1000 awake bodies, up to about four threads.
- Bullets cost a sweep against every nearby body in each step. Continuous collision against static shapes costs little.
- Chains are cheaper than boxes for terrain. A chain segment has no area, and its neighbors smooth its contacts. One merged outline replaces many tiles.
- Queries cost in proportion to the shapes they find. Every ray cast costs a walk through the tree of shapes. Send thousands of rays per frame through `world:raycastBatch`, which spreads them over the job system.
- Events cost a Lua call each. So bodies that raise events nobody reads turn their switches off.
- Reading positions one property at a time costs a call across the Lua boundary per value. The method `world:readTransforms` reads thousands of bodies in one call.
- Fluids cost in proportion to their particles and the neighbors of each particle.

### Debug and Release builds

A Debug build of the engine has no optimizations, so it runs physics several times slower than a Release build. A pile of 4000 falling boxes takes about 27 milliseconds a step on one thread in a Debug build, and 2.1 in Release. The desktop player of `haylen app run` and the apps built for each target use the Release SDK. An app builds against a Debug SDK only with `--engine-config Debug`, once `haylen sdk build --config Debug` built it, to debug the engine itself. Measure physics with `haylen engine bench --suite physics2d`, as the [build guide](../tools/build.md) describes.

### The physics benchmark

The command `haylen engine bench --suite physics2d` builds `haylen-physics2d-benchmark` in Release and runs it on the headless platform. It prints the workers of the job system. Then, for each scene, it prints the average time of one step or one operation in milliseconds. These numbers come from an Apple silicon Mac with a Release build. Absolute values vary from machine to machine and from run to run.

| Scene | What it measures | Average ms |
| --- | --- | --- |
| Pile of 4000 boxes falling, 1 thread | A step of 4000 boxes of 20 units that fall into a pit and pile up, on one thread. | 2.12 |
| Pile of 4000 boxes falling, 2 threads | The same pile on two threads. | 1.75 |
| Pile of 4000 boxes falling, 4 threads | The same pile on four threads. | 1.53 |
| Pile of 4000 boxes falling, 8 threads | The same pile on eight threads. | 1.52 |
| Pile of 4000 boxes at rest, sleeping on | A step of the pile after ten seconds, asleep, on four threads. | 0.000 |
| Pile of 4000 boxes at rest, sleeping off | A step of the same settled pile with sleeping off. | 1.55 |
| Pyramid of 60 rows (1830 boxes), 1 thread | A step of a pyramid of 1830 boxes that never sleep, on one thread. | 0.84 |
| Pyramid of 60 rows (1830 boxes), 4 threads | The same pyramid on four threads. | 0.61 |
| Pyramid of 40 rows, 2 sub-steps | A step of a pyramid of 820 boxes that never sleep, on four threads, with 2 sub-steps. | 0.27 |
| Pyramid of 40 rows, 4 sub-steps | The same pyramid with 4 sub-steps. | 0.36 |
| Pyramid of 40 rows, 8 sub-steps | The same pyramid with 8 sub-steps. | 0.54 |
| Chain of 300 links with a heavy ball | A step of 300 capsules joined by hinges that swing a ball twenty times denser. | 0.064 |
| 20 ragdolls tumbling down stairs | A step of 20 ragdolls 200 units tall that fall down ten stairs. | 0.10 |
| Fluid of 1800 particles, whole step | A step of a tank of fluid with six floating crates, the fluid included. | 0.57 |
| Fluid of 4000 particles, whole step | The same tank with 4000 particles. | 1.0 |
| Fluid of 8000 particles, whole step | The same tank with 8000 particles. | 1.45 |
| 10000 ray casts through a pile of 2000 boxes | 10000 rays of 600 units cast one by one down into a settled pile, in one run. | 7.1 |
| 10000 circle queries in a pile of 2000 boxes | 10000 circle queries of radius 40 in the same pile, in one run. | 14.9 |
| Read the transforms of 5000 bodies | One `readTransforms` call over 5000 bodies. | 0.026 |
| Read the transforms of 5000 bodies, interpolated | The same call with interpolation. | 0.043 |
| Pile of 2000 boxes stepped from Lua | A step of a pile of 2000 boxes called from Lua on one thread. | 0.89 |
| Pile of 2000 boxes stepped from Lua with listeners | The same step with listeners of `hit` and `contactBegin` in Lua. | 0.92 |

The benchmark also prints the time of the fluid pass alone next to each whole step. It prints the time of the debug drawing of a pile of 2000 boxes, and the number of events that reached Lua.

### Tuning the threads

The physics benchmark also steps a drum: a square box that turns, half full of 2500 boxes that tumble in every step and never sleep. It steps the drum at 60 Hz, at 30 Hz and at a step that varies from 1/120 to 1/30 of a second, each on 1, 2, 3 and 4 threads. After each row of several threads it prints how much of the time of one thread they save.

The words after `--` change the drum, and any of them makes the benchmark step the drum alone:

| Option | Meaning | Default |
| --- | --- | --- |
| `--bodies` | The counts of boxes, separated by commas. | `2500` |
| `--threads` | The counts of threads, separated by commas. Name `1` first to see what the others save. | `1,2,3,4` |
| `--parallel-bodies` | The count of awake bodies from which a world uses its threads. | `1000` |

```sh
haylen engine bench --suite physics2d -- --threads 1,2,4,6
haylen engine bench --suite physics2d -- --bodies 250,500,1000,2000 --threads 1,4 --parallel-bodies 1
```

The second command shows from how many bodies the threads pay on a machine. The threads run at every count there, so the first count whose row of four threads saves time is the one from which they help.

### What the numbers say

- On four threads, a large awake pile steps about a quarter faster, and so does a large pyramid. Four more threads add almost nothing, which is why worlds default to at most four. Small worlds, such as the chain and the ragdolls, stay on one thread, where they cost what they cost without threads.
- A pile at rest costs nothing while it sleeps, and as much as a falling pile while it is kept awake.
- Going from 2 to 4 sub-steps adds about a third to the step. Going from 4 to 8 adds about a half.
- Joints and ragdolls are cheap: a chain of 300 links and 20 ragdolls step in about a tenth of a millisecond.
- A fluid of thousands of particles costs about a millisecond. Its cost grows slower than its particles, because its passes run in parallel.
- A ray cast costs about 0.7 microseconds, and a circle query that returns its bodies about 1.5. The timings of one run of each are noisy.
- Reading 5000 transforms in bulk costs about 5 nanoseconds per body.
- Stepping from Lua costs what the step costs. The hit and contact callbacks of a pile of 2000 boxes add less than the noise of the run.

### A frame of thousands of bodies

The test Many bodies (`STR-002`) of the test project shows what a whole frame of a physics game costs. For these numbers it holds a bin of 8000 toys of four shapes, each one a Box2D body, with about 27,000 contacts. A blast every three seconds keeps them awake. One sprite batch, filled by `world:readTransforms` with interpolation, draws them under the UI of the test. A small driver in a copy of the test project sets the load through the methods of the test, lets the toys settle for 8 seconds once the chutes poured them, and then samples 3 seconds, with the Release engine of each platform. The physics step is the average of `world:stats().stepTime` over those seconds, and the average frame comes from `debug.frame().time`, the time the engine spends on a frame. Each platform ran the load three times, and the table gives the middle run. The [numbers of the stress tests](../../samples/tests/README.md#numbers-of-the-stress-tests) describe the driver and give the other loads of the test.

| Platform | Physics step | Average frame | Notes |
| --- | --- | --- | --- |
| macOS on an Apple M5 Pro, 5 performance and 10 efficiency cores, Metal | 1.96 ms on the job system | 1.70 ms, 120 frames per second | The desktop player in a window of 1600 by 900 points with `window.vsync` off, while builds ran on the machine. The world steps 60 times per second, so every other frame pays a step, and the three runs stepped in 1.48 to 2.02 ms. |
| Chrome on the same Mac, WebGPU | 2.13 ms on the one thread of the web | 3.47 ms, 60 frames per second | The page that `haylen app build --target web --config Release` makes, in a window of Chrome. The three runs stepped in 1.75 to 2.58 ms. |
| Android emulator on the same Mac, arm64 | 5.34 ms | 30.86 ms, 32 frames per second | The emulator runs arm code natively but draws without a window through Vulkan on llvmpipe, a GPU in software, so its frame says nothing of a device, and its step runs on the 4 cores the emulator gives it. The three runs stepped in 4.67 to 7.64 ms. |

A sample of the main thread of the macOS run, taken with `sample` over eight seconds, splits the frame like this:

- The physics step takes 40 percent of the samples. The main thread runs tasks of the solver of Box2D itself while the workers run the others.
- Waiting in the event loop of the system for the next frame of the display takes 36 percent.
- The Lua update of the test takes 10 percent, of which `readTransforms` takes 6.
- The Lua drawing of the test, the UI, the renderer and the submission take about 9 percent together.

On the workers, the tasks of the solver of contacts take most of the work, then the bodies that the step finishes and the collision of the shapes, all inside Box2D, and the workers wait for tasks most of the time.

What follows from it:

- The step of Box2D is most of the cost of a physics game. Around it, the engine reads thousands of transforms in one call, fills the batch that draws them, runs the Lua of the test, lays out the UI and draws, in about half the time of the step.
- With 8000 awake toys, the one thread of the web build steps in about 1.1 times the time of the native step on the job system, and the page holds 60 frames per second.
- Letting the pile sleep is still the largest saving. A settled bin of 3000 toys steps in no time once it sleeps, and the blasts of the test keep it awake on purpose.
- Emulators and simulators measure the CPU of the Mac, not the device. So take the budget of awake bodies of a phone or a TV from the readout of the test on the device itself.

## From C++

The C++ API lives in `haylen/2d/physics/`, in the namespace `haylen::physics2d`.

- A `PhysicsWorld2D` takes its `WorldSettings2D`, a `std::shared_ptr` to the `Backend2D` that simulates it, which it keeps alive, and, for more than one thread, the job system of the engine, as in `physics2d::PhysicsWorld2D world({.threads = 4}, backend, &engine.getJobs())`. The plugin `Physics2DPlugin` keeps the physics world of each `nodes::World`, such as the one that `core::Scene::getWorld` returns. Its `getWorld(world)` gives it, made the first time with `getDefaultSettings()`, and `createWorld(world, settings)` or `createWorld(world, settings, backend)` makes it on the job system of the engine with the selected backend or another one of its registry, in place of the one the world had. The default settings hold the `physics2d` section of `haylen.json` that `WorldSettings2D::readSection` read, with the categories of `getCategories()`, a `CollisionCategories2D`. The 2D tree of the world takes the physics world, the world of nodes removes it when it is removed itself, `findWorld(world)` returns it while it lives, and the debug drawing shows every world the plugin made. A world of more than one thread without a job system throws `std::invalid_argument` with `A physics world with more than one thread needs a job system.`.
- `Body2D` and `Joint2D` are handles. A handle turns invalid when what it refers to goes, or when its world goes, and `getWorldKey` names the world it belongs to, the `getKey` of its `PhysicsWorld2D`, which no other world of the process shares. `PhysicsWorld2D::addJoint` takes the type, the first body, the second body or `std::nullopt` for a joint to the world, and the `Joint2D::Options` with its `Joint2D::Motor` and `Joint2D::Spring`, and a `PhysicsWorld2D::JointBreak` holds the joint, its bodies and the `Joint2D::Load` that broke it.
- `CollisionShape2D` is a value that never changes, which `CollisionShape2D::make` returns as a `std::shared_ptr<const CollisionShape2D>` that bodies of any world share. Its `Geometry` is one of `Circle`, `Box`, `Capsule`, `Segment`, `Polygon`, `Chain` and `Compound`, whose `Child` holds the shape, its place and an optional `PhysicsMaterial2D`, `CollisionFilter2D` and sensor flag. A body takes the shape, the material, the filter, the sensor flag and the events in its `Body2D::Options` and changes them with `setShape`, `setMaterial`, `setFilter`, `setSensor`, `setEvents`, `addChild` and `removeChild`.
- The queries live in the world: `PhysicsWorld2D::raycast`, `raycastAny` and `raycastAll` take a `math::Ray2D`, `castShape`, `castShapeAny` and `castShapeAll` take a shape, a `Body2D::Transform` and a motion, and `overlapShape`, `queryPoint`, `queryCircle`, `queryRect` and `pick` fill a list of `Body2D` values, each body once. Each one takes a `PhysicsQueryFilter2D` last, and `raycastBatch` casts a `RayBatch2D` on the job system of the world with a filter without `accept`. The method `raycastBatchAsync` takes the batch as a `std::shared_ptr`, casts it on the workers while frames go on and calls its completion on the frame thread once every ray is cast, and it throws `std::logic_error` with `A 2D physics world casts a ray batch in the background only with the job system of the engine.` for a world without one. The lists are arguments that the query clears first and that allocate nothing once they grew, so a query in every frame costs no allocation.
- A `RaycastHit2D` holds a `math::RayHit2D` with the point, the normal, the distance and the fraction, the body, and the index of the child of the compound it met as `shape`, counted from 0 in C++, as a `ContactEvent2D` and a `SensorEvent2D` do. A `CollisionFilter2D` holds a `category` and a `mask` of 32 bits and a `group`, with `canCollide` for two parts and `canFind` for a query.
- A query throws `std::invalid_argument` with a sentence that names what to change for a point that is not finite or lies past the hundred kilometers that a world holds, for a ray whose direction is not of length one and for bodies to ignore that are not live bodies of the world.
- `Rope2D`, `Ragdoll2D`, `Vehicle2D`, `TopDownVehicle2D`, `Character2D`, `RigidCharacter2D`, `Grabber2D`, `ForceField2D`, `Fluid2D`, `Terrain2D`, `Explosion2D`, `Fracture2D`, `PathPredictor2D` and `RayBatch2D` are the helpers that the Lua module wraps, with the same options and errors.
- Code that acts on a world in every step adds a function with `PhysicsWorld2D::addStepHook(PhysicsWorld2D::StepPhase::Before, hook)`, which runs before the simulation advances, where forces apply. With `StepPhase::After`, it runs where the positions of the step are known. It returns a `core::Connection`, whose `disconnect` takes the function out again, and takes the `core::Lifetime` of an owner last, which ends the hook with it. A hook may add and remove hooks, or destroy the world, which ends the step. Each phase runs the hooks it had when it began, except those that ended since. A function of `PhysicsWorld2D::addDestroyHook` runs once as the world ends, while its simulation still lives. Vehicles, force fields and fluids work this way.
- `PhysicsWorld2D::getInterpolatedTransform` blends one body, `PhysicsWorld2D::collectAwakeBodies` fills a list with the bodies that the last step moved, `PhysicsWorld2D::computeStateHash` hashes every body and joint of the world and `PhysicsWorld2D::getStats` returns a `WorldStats2D` with the counts and times of the last step.
- `PhysicsWorld2D::save` writes the state of a world into a `PhysicsWorld2D::State`, which it reuses, and `PhysicsWorld2D::restore` takes the world back to it, as the section [Snapshots and rollback](#snapshots-and-rollback) describes. A `core::StatePart<physics2d::PhysicsWorld2D>` makes a world a part of the snapshots, as in `engine.getSnapshots().add("physics2d", part.getClient(), owner)`. A state that no world saved, or a state of a world that holds other bodies, joints or helpers, throws `std::invalid_argument`. The backend of a world gives the operations through `Simulation2D::saveState`, `restoreState` and `computeLayoutHash`, so another backend joins the snapshots the same way. A helper that keeps a state of its own, such as a vehicle of a plugin, implements `WorldHelper2D` and joins a world with `PhysicsWorld2D::addHelper`, and its state goes into the bytes through `physics::StateBytes`, as the motion of a character of a backend does through `CharacterMotion2D::saveState`.
- `Physics2DPlugin::getBodyType` names the `body2d` component type and `Physics2DPlugin::findBody` returns the `Body2D` that a component built, while `Physics2DPlugin::findNode` returns the node whose component built a body.
- `BodyEvents2D` hears what the body of a `body2d` component meets, with the node of the other body.

### Contact listeners

A C++ plugin that must act inside a step, such as one that lets bodies pass through each other by a rule of its own or makes some surfaces slippery for some bodies, adds a `physics2d::ContactListener2D` to the world with `PhysicsWorld2D::addContactListener` and takes it out with `removeContactListener`. Its `validate` decides whether two bodies whose filters collide may touch, and its `adjust` changes the friction and the restitution of a contact that begins or continues, which comes with its normal, its points and the speed at which the bodies close in. The world calls its listeners on the threads of the step while the bodies move, so a listener only compares the bodies it receives with data of its own that no step changes, and never calls the bodies or the world. The world asks again whenever the bodies of a contact move against each other, and a contact between bodies that rest against each other keeps the answer and the material it had. Lua never runs on the threads of a step, so scripts add no listener and use filters, [rules for contacts](#rules-for-contacts), one-way platforms and the events of the world. The rules of a world decide before its listeners, which never hear a pair that the rules keep apart.

```cpp
#include "haylen/2d/physics/ContactListener2D.hpp"

class Ghosts final : public haylen::physics2d::ContactListener2D {
  public:
    bool validate(const haylen::physics2d::Body2D& first, const haylen::physics2d::Body2D& second) override {
        return first != ghost && second != ghost;
    }

    void adjust(const haylen::physics2d::ContactEvent2D& contact, Settings& settings) override {
        settings.friction = contact.first == ice || contact.second == ice ? 0.0F : settings.friction;
    }

    haylen::physics2d::Body2D ghost;
    haylen::physics2d::Body2D ice;
};
```

A plugin of any language that calls C takes part in the contacts with a `haylen.physics2d.ContactFilter2D`, which `addContactFilter` of `haylen.physics2d.Worlds2D` adds to a world under an owner and `removeContactFilter` takes out. Its `validate` and its `adjust` receive the handles of the bodies and the same contact, on the same threads. A filter answers from the two bodies, the contact and data that no step changes, and never from something that it changed itself in the same step, since the threads of a step find the contacts in any order. The filters of a world run in the order they were added for every contact. A filter that keeps a counter, draws random numbers or reads the clock in there gives another result on another machine, so a match with rollback parts. What a filter reads belongs to the plugin, so a plugin that changes it in a match saves it with the [snapshots](../network/architecture.md#the-snapshots-of-a-closed-model) of the app. This filter opens a door for the players of one team:

```c
static bool doorValidate(void* self, HaylenHandle first, HaylenHandle second) {
    const Door* door = (const Door*)self;
    return (first != door->body || !doorTakes(door, second)) && (second != door->body || !doorTakes(door, first));
}

static HaylenResult doorAdjust(void* self, const HaylenPhysics2DContactFilter2DContact* contact, const HaylenPhysics2DContactFilter2DContactMaterial* material, HaylenPhysics2DContactFilter2DContactMaterial* result, HaylenError* error) {
    *result = *material;
    return HAYLEN_RESULT_OK;
}

static HaylenResult doorHang(Door* door, HaylenHandle world, HaylenError* error) {
    static const HaylenPhysics2DContactFilter2DTable table = {doorValidate, doorAdjust};
    const HaylenPhysics2DWorlds2DTable* worlds = (const HaylenPhysics2DWorlds2DTable*)door->worlds.table;
    const HaylenObject filter = {&table, door};
    return worlds->addContactFilter(door->worlds.self, world, filter, door->owner, &door->filter, error);
}
```

### Backends

A backend is the physics engine that simulates the worlds. The built-in backend is Box2D, named `box2d`, which the [optional built-in plugin](../core/plugins.md#optional-built-in-plugins) `haylen.physics2d.box2d` adds to the registry, so an app whose plugin brings another backend removes it in `engine.remove` and ships without Box2D. Box2D is a dependency that the engine pins, and the backend lives in `engine/src/2d/physics/box2d/`, the only place of the engine that includes the headers of Box2D or names its types, which a test of the repository checks.

The `physics2d::Physics2DPlugin` keeps the backends in its `physics2d::BackendRegistry2D`, where `box2d` joins as any backend of a plugin does. Every new world takes the selected backend. The app picks it by name with the key `backend` of the `physics2d` section of `haylen.json`, and without the key the registry selects the backend it got first, `box2d`. The key names a backend that a plugin adds later, since plugins add their backends once the plugin of 2D physics started, and a world made while the named backend is missing fails with a sentence that lists the registered backends instead of taking another one.

```json
{
    "physics2d": {
        "backend": "acme"
    }
}
```

A C++ plugin adds its backend in its own `start`, and `select` or `choose` of the registry picks another backend from C++ while the app runs. A backend joins under an owner, here the plugin, and leaves the registry when the owner ends or when the `core::Connection` that `add` returns is disconnected. The worlds that it simulates keep it alive and go on. A selected backend that left stays selected by its name, so a new world fails with the sentence of a missing backend and never takes another one in silence.

```cpp
void AcmePhysicsPlugin::start(haylen::core::Engine& engine) {
    haylen::physics2d::BackendRegistry2D& backends = engine.getService<haylen::physics2d::Physics2DPlugin>().getBackends();
    backends.add(std::make_shared<AcmeBackend>(), getLifetime());
}
```

Each world picks its backend when it is made, so one app runs some worlds on one backend and others on another. A world takes the selected backend unless Lua names another with the option `backend` of `physics2d.world`, or C++ hands one of the registry to `Physics2DPlugin::createWorld`. Shapes are values of their own that every backend builds into the parts of its bodies, so the same shape serves the worlds of every backend.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local crowd = physics2d.world(nodesWorld, {backend = 'acme'})
print(crowd.backend, table.concat(physics2d.backends(), ', '))
```

```cpp
haylen::physics2d::Physics2DPlugin& physics2d = engine.getService<haylen::physics2d::Physics2DPlugin>();
const std::shared_ptr<haylen::physics2d::Backend2D> acme = physics2d.getBackends().get("acme");
const std::shared_ptr<haylen::physics2d::PhysicsWorld2D> crowd = physics2d.createWorld(*scene.getWorld(), physics2d.getDefaultSettings(), acme);
```

A backend implements `physics2d::Backend2D`, which makes a `physics2d::Simulation2D` for each world. The world checks every value before it reaches the simulation, keeps the settings and the handles of bodies and joints, runs the step hooks, routes the contact listeners through the `Simulation2D::ContactHandler` that it hands the simulation and ends the simulation when the world ends, so code that uses a world, its helpers and the Lua module behave the same with every backend. The built-in backend runs the contact listeners through the pre-solve callback of Box2D, which a patch of the engine gives the material of each contact.

### Backends of the plugin contract

A plugin of any language brings a backend through the [plugin contract](../reference/contract.md). The registry `haylen.physics2d.Backends2D` adds a backend under an owner, removes it and finds a backend by its name. A backend that `find` returns is the object of its plugin, or a loan of a backend of the engine, such as `box2d`, so a plugin wraps the built-in backend instead of writing a physics engine of its own. A backend that leaves, through `remove` or because its owner ends, destroys every world that it simulates first.

A backend of the contract implements the interface `haylen.physics2d.Backend2D`, whose `createSimulation` makes the `haylen.physics2d.Simulation2D` of one world with the settings of the world. The simulation offers what `physics2d::Simulation2D` offers in C++, with bodies, joints, parts and characters as handles. The world still checks every value before it crosses, so a backend of a plugin receives only values that the engine accepts. The shapes of the bodies cross as handles of `haylen.physics2d.Shapes2D`, which reads their geometry, the points of polygons and chains, the pieces of a compound and the children of a compound with their material, filter and sensor flag. A handle of a shape stays valid while a body holds the shape, and for the length of the call of a query that casts it.

```cpp
class RelayBackend final : public haylen::physics2d::Backend2DProvider {
  public:
    explicit RelayBackend(haylen::physics2d::Backend2DClient inner) noexcept : box2d(inner) {}

    std::string_view getName() noexcept override {
        return "relay";
    }

    haylen::physics2d::PhysicsCapabilities2D getCapabilities() noexcept override {
        return box2d.getCapabilities();
    }

    haylen::physics2d::Simulation2DClient createSimulation(const haylen::physics2d::Simulation2DClient::Settings& settings) override {
        return box2d.createSimulation(settings);
    }

  private:
    haylen::physics2d::Backend2DClient box2d;
};

void RelayPlugin::start(haylen::core::Engine& engine) {
    const auto backends = engine.getClient<haylen::physics2d::Backends2DClient>();
    owner = engine.getClient<haylen::core::LifetimesClient>().create({});
    backend = std::make_unique<RelayBackend>(backends.find("box2d"));
    backends.add(backend->getClient(), owner);
}
```

### Capabilities of a backend

Every backend simulates bodies: it adds and moves them, steps them, pushes them and reports their contacts. Everything else is a capability, which a backend names in `getCapabilities` and brings with its functions. Box2D names every one. A small solver, such as the [backend of dust](../core/extending.md#a-backend-of-2d-physics) of the guide of plugins, names none and leaves their functions out.

| Capability | What it opens to the app | Functions of `Simulation2D` |
| --- | --- | --- |
| `joints` | Joints, ropes, bridges, ragdolls, grabbers and vehicles | `addJoint`, `readJointBreaks` and the other functions of joints |
| `rayQueries` | Ray casts, ray batches, sight, muffled noises, the shield of explosions and particles that hit the world | `castRay`, `castRayAll`, `castLine` |
| `shapeQueries` | Shape casts, overlaps, picking, sight, explosions and grabbers | `castShape`, `castShapeAll`, `overlapShape`, `queryPoint`, `queryCircle`, `queryRect`, `pick`, `findBodies` |
| `contacts` | What a body touches now and what lies in its sensors, and vehicles, which read their wheels | `readBodyContacts`, `isTouching`, `collectOverlaps` |
| `contactFilter` | Contact listeners and contact rules | `setContactFilter` |
| `shapeParts` | Fluids, force fields, fractures, explosions, grabbers, outlines, occluders of lights and particles of the GPU that hit the world | `readParts`, `overlapParts`, `readBodyOutlines`, `getClosestPoint`, `isSolidPolygon`, `applyWind` |
| `characters` | Characters | `createCharacter` |
| `snapshots` | Saved states and state hashes, which rollback needs | `saveState`, `restoreState`, `computeStateHash`, `computeLayoutHash` |
| `oneWayPlatforms` | Materials with `oneWay`, and `dropThrough` | `setDroppingThrough`, `isDroppingThrough` |
| `motionLocks` | Bodies whose rotation or axes are locked | `getMotionLocks`, `setMotionLocks` |
| `massSettings` | A mass, a center of mass or an inertia of its own for a body | `setMassData`, `resetMass` |
| `mutableCompounds` | Children that a compound gains and loses while the contacts of the others go on | `addChild`, `removeChild` |
| `debugDrawing` | The debug drawing `physics2d` | `debugDraw` |

An app that asks for a capability that its backend does not name gets the error `unsupported`, such as `The 2D physics backend "dust" simulates no joints.` An option that needs a capability asks for it too, such as `locks` of a body, and a helper of the world fails as it is made and never inside a step. The app asks first with [`physics2d.capabilities`](../lua-api/physics2d.md#physics2dcapabilitiesbackend) or `world.capabilities`, and C++ with `Backend2D::getCapabilities` or `PhysicsWorld2D::getCapabilities`.

The engine compares the functions of a simulation with the capabilities when the backend makes it for a new world. A simulation that lacks a function of a capability that its backend names, or gives one of a capability that the backend does not name, fails the world with a sentence that names both. In C++, a provider passes `this` to its base class, which leaves out of the table what the class does not override, so a forgotten function shows there too.

A backend may also leave out `toWorldPoint`, `toLocalPoint`, `toWorldVector`, `getVelocityAt`, `hasFastRotation`, `getActiveBodyCount` and `wakeAll`. They need no capability, since the world works them out from the transform, the velocities, the options and the count of the bodies.

A body takes the structs of the contract that its backend reads in `next` of `Body2D::Options`, such as the material of a solver of a plugin, which the backend finds in the chain of the options of `addBody`. A backend skips a struct that it does not know, and refuses one that its writer marks as required with the code `unsupported`, as the built-in backend does with every struct.

The service `haylen.physics2d.Worlds2D` also adds the helpers of plugins to a world under an owner, so what a plugin adds to a world rolls back with it. A helper of the interface `haylen.physics2d.WorldHelper2D` keeps a state of its own in the snapshots of the world: it writes the state as pieces, takes it back from the front of the bytes and answers how many it read, and mixes its state into the state hash of the world. A helper leaves when it is removed or its owner ends.

Lua lists the backends with `physics2d.backends()`, reads what one offers with `physics2d.capabilities(backend)` and names one with the option `backend` of `physics2d.world`, while backends and helpers are written in C++ or another language that calls C, since a step runs on the workers of the engine, where Lua never runs.

### Worlds and bodies from plugins

A plugin of any language works with the physics of the app through two services of the [plugin contract](../reference/contract.md). The service `haylen.physics2d.Worlds2D` asks a world what it holds and hears its steps, and `haylen.physics2d.Bodies2D` reads, moves and pushes its bodies.

The function `getOfTree` returns the physics world that the 2D nodes of a scene join, by the key of their tree. A body is named by its world and its handle. The function `findOfNode` returns both for the component `body2d` of a node, and `findNode` returns the node of a body, such as the body that a ray hit. A new component builds its body at the next frame, and until then the handle is 0. The handle of a body that was removed fails with `stale`.

| What a plugin wants | Functions |
| --- | --- |
| Find what lies on a line | `raycast`, `raycastAny`, `raycastAll`, and `raycastBatch` for many rays in one call over views of floats |
| Find what a moving shape meets | `castShape`, `castShapeAny` and `castShapeAll`, with a shape of `haylen.physics2d.Shapes2D.create` |
| Find what an area holds | `overlapShape`, `queryPoint`, `queryCircle`, `queryRect` and `pick` |
| Hear the contacts, hits, sensors and broken joints | `listen`, which hands over every event of a step in one list |
| Act before or after each step | `addStepHook` with an object of the interface `haylen.physics2d.StepHook2D` |
| Take part in the contacts | `addContactFilter` with an object of the interface `haylen.physics2d.ContactFilter2D` |
| Move and push a body | `setTransform`, `moveTo`, `setLinearVelocity`, `setAngularVelocity`, `applyForce`, `applyImpulse`, `applyTorque` and `applyAngularImpulse` of `Bodies2D` |
| Reach every other property of a body | `Bodies2D.getInstance`, whose object `haylen.core.Types` reads and writes by the names of [`Body2D`](../lua-api/physics2d.md#body2d) |

The filter of a query finds nothing while its `mask` is 0, so a plugin sets it to `UINT32_MAX` for every category.

A force acts for one step, so a push that lasts comes from a step hook. This hook of a plugin in C blows the body of a node to the right:

```c
static HaylenResult windRun(void* self, HaylenHandle world, float deltaSeconds, HaylenError* error) {
    WindState* state = (WindState*)self;
    const HaylenPhysics2DBodies2DTable* bodies = (const HaylenPhysics2DBodies2DTable*)state->bodies.table;
    const HaylenVec2 force = {400.0F, 0.0F};
    HaylenPhysics2DBodies2DPushOptions options;
    HaylenPhysics2DBodies2DBodyOfNode found;
    HaylenResult result = bodies->findOfNode(state->bodies.self, state->tree, state->node, &found, error);
    (void)deltaSeconds;
    if (result != HAYLEN_RESULT_OK || found.body == 0) {
        return result;
    }

    memset(&options, 0, sizeof options);
    options.header.type = HAYLEN_PHYSICS2D_BODIES2D_PUSH_OPTIONS_TYPE;
    return bodies->applyForce(state->bodies.self, world, found.body, force, &options, error);
}

static HaylenResult windBlow(WindState* state, uint64_t tree, uint64_t node, HaylenError* error) {
    static const HaylenPhysics2DStepHook2DTable hookTable = {windRun};
    const HaylenPhysics2DWorlds2DTable* worlds = (const HaylenPhysics2DWorlds2DTable*)state->worlds.table;
    const HaylenObject hook = {&hookTable, state};
    HaylenHandle world = 0;
    HaylenHandle added = 0;
    HaylenResult result = worlds->getOfTree(state->worlds.self, tree, &world, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    state->tree = tree;
    state->node = node;
    return worlds->addStepHook(state->worlds.self, world, HAYLEN_PHYSICS2D_WORLDS2D_STEP_PHASE_BEFORE, hook, state->owner, &added, error);
}
```

A step hook and a listener run inside a step on the frame thread, and both may call every function of these services, of [`Joints2D` and `Characters2D`](#joints-and-characters-from-plugins) and of [`Vehicles2D` and `Ragdolls2D`](#vehicles-and-ragdolls-from-plugins) and of [`ForceFields2D` and `SoundOcclusions2D`](#force-fields-and-occlusions-of-sounds-from-plugins): they cast rays, push and move bodies and change the gravity. Hooks and listeners run in the order in which they were added, and the events of a step come in the order that the same steps repeat, so a plugin that decides by them alone keeps a game with rollback in step on every device. While the backend itself moves the bodies, such as in a contact filter, the world is half way between two states, so every call on it fails with `invalid` and a sentence that says to use a step hook.

The 2D physics plugin registers `Body2D`, `Joint2D`, `Character2D`, `RigidCharacter2D`, `Vehicle2D`, `TopDownVehicle2D` and `Ragdoll2D` in the [type registry](../core/types.md) of the engine, by the property names that Lua gives them. So the object of a body, a joint or a car travels between plugins and scripts, a tool reads and writes a body by the names of its properties, and the inspector lists a body that C++ watches.

A world that a script makes again with `physics2d.world(world, options)` ends the one before it, with the handles, the hooks and the listeners that a plugin had there. The plugin then asks `getOfTree` again.

### Joints and characters from plugins

The service `haylen.physics2d.Joints2D` joins the bodies of the app. The function `add` takes a world, an owner and the options of the [joint](#what-a-world-holds): its type, the first body, the second body or 0 for the world, and the point in the world where it holds them. Every other option may stay zero and then takes its default, such as no limits, no motor and no break force. The owner removes its joints as it ends, and the owner 0 leaves a joint until `remove`.

| What a plugin wants | Functions of `Joints2D` |
| --- | --- |
| Add and remove a joint | `add` and `remove` |
| Find the joints of a body, whoever added them | `listJoints` |
| Let a joint go and hold again | `disable`, `enable` and `isEnabled` |
| Read what a joint does | `getType`, `getBodies`, `getLoad`, `getValue` and `getVector`, such as the angle of a hinge or the two ends of a rope |
| Drive a joint | `setMotor`, `setLimits`, `setSpring`, and `setVector` for the target of a target joint |
| Choose when a joint breaks | `setBreakLimits`, where 0 is no limit |
| Hand a joint to a script and take one from it | `getInstance` and `fromInstance`, with the registered type `Joint2D` |

A joint that breaks reaches `Worlds2D.listen` as an event of the kind `jointBreak`, with its handle, its bodies and the load that it held. A number that the type of a joint lacks, such as the length of a hinge, fails with `invalid` and a sentence that names the types that have it.

This function of a plugin in C hangs a lamp from the ceiling on a rope that a hard pull breaks:

```c
static HaylenResult lampHang(LampState* state, HaylenHandle world, HaylenHandle lamp, HaylenVec2 hook, HaylenVec2 top, HaylenError* error) {
    const HaylenPhysics2DJoints2DTable* joints = (const HaylenPhysics2DJoints2DTable*)state->joints.table;
    HaylenPhysics2DJoints2DOptions options;
    memset(&options, 0, sizeof options);
    options.header.type = HAYLEN_PHYSICS2D_JOINTS2D_OPTIONS_TYPE;
    options.motor.header.type = HAYLEN_PHYSICS2D_SIMULATION2D_MOTOR_TYPE;
    options.motor.spring.header.type = HAYLEN_PHYSICS2D_SIMULATION2D_SPRING_TYPE;
    options.spring.header.type = HAYLEN_PHYSICS2D_SIMULATION2D_SPRING_TYPE;
    options.type = HAYLEN_PHYSICS2D_SIMULATION2D_JOINT_TYPE_DISTANCE;
    options.first = lamp;
    options.point = hook;
    options.secondPoint = top;
    options.hasSecondPoint = true;
    options.breakForce = 5000.0F;
    return joints->add(state->joints.self, world, state->owner, &options, &state->rope, error);
}
```

The service `haylen.physics2d.Characters2D` makes [characters](#characters-on-slopes-and-steps) that walk. A plugin asks for a character with `create` and moves it once in each step with `move`, normally from a step hook. The function `clip` then takes the speed into the ground, the walls and the ceilings out of the velocity, `getState` tells where the character stands and what it touches, and `dropThrough` lets it fall through a one-way platform. Every option of a character counts as it is, so a plugin takes the options from `getDefaultOptions` and changes what it needs. A character goes with `release`, with its owner or with its world, and its state joins the saved states of the world, so it rolls back with it. The function `createRigid` makes the [rigid character](../lua-api/physics2d.md#rigidcharacter2d) that the world throws around, with a shape of `haylen.physics2d.Shapes2D` and the options of `getDefaultRigidOptions`. The solver moves it, so a plugin sets its velocity with `setVelocity` instead of calling `move`. The function `switchShape` lets a character of either kind crouch and stand up where it fits. The function `isRigid` tells the two kinds apart, and a function that the kind of a character lacks fails with `invalid`.

The characters that the scripts and the C++ code of the app made are the same to a plugin. The function `listCharacters` writes every character of a world, `findOfBody` finds the one whose body a ray hit, and `fromInstance` takes the one that a script hands over, as an object of the registered type `Character2D` or `RigidCharacter2D`, which `getInstance` returns for any character. A character has one handle for as long as it lives, however a plugin reached it.

### Vehicles and ragdolls from plugins

The service `haylen.physics2d.Vehicles2D` adds and drives [vehicles](../lua-api/physics2d.md#vehicle2d), those seen from the side and those [seen from above](../lua-api/physics2d.md#topdownvehicle2d). A vehicle is known by its world and the body of its chassis, so everything that `Bodies2D` does to a body works on the car too. A plugin reaches every vehicle of a world the same way, whether a plugin, a script or C++ made it.

| What a plugin wants | Functions of `Vehicles2D` |
| --- | --- |
| Add a car | `getDefaultOptions` and `add` for one seen from the side, `getDefaultTopDownOptions` and `addTopDown` for one seen from above |
| Take a vehicle out | `remove`, the end of its owner or the end of its world |
| Find the vehicles of the app | `listVehicles`, and `getKind` for where one is seen from |
| Drive | `setInput` and `getInput`, whose fields `forward` and `brake` drive both kinds, and `right` and `handBrake` those seen from above |
| Read how a vehicle moves | `getState`, such as the speed for the sound of the engine or the slip for the smoke of the tires, and `getWheels` for the wheels of a car seen from the side |
| Hand a vehicle to a script and take one from it | `getInstance` and `fromInstance`, with the registered types `Vehicle2D` and `TopDownVehicle2D` |

Every option of a vehicle counts as it is, so a plugin takes the default options and changes what differs. This function of a plugin in C stops the car that a ray hit, such as one that ran over a spike strip:

```c
static HaylenResult spikeStop(const HaylenObject* service, HaylenHandle world, HaylenHandle car, HaylenError* error) {
    const HaylenPhysics2DVehicles2DTable* vehicles = (const HaylenPhysics2DVehicles2DTable*)service->table;
    HaylenPhysics2DVehicles2DInput input;
    const HaylenResult result = vehicles->getInput(service->self, world, car, &input, error);
    if (result != HAYLEN_RESULT_OK) {
        return result;
    }

    input.forward = 0.0F;
    input.brake = 1.0F;
    return vehicles->setInput(service->self, world, car, &input, error);
}
```

The service `haylen.physics2d.Ragdolls2D` adds and reaches [ragdolls](../lua-api/physics2d.md#ragdoll2d). A ragdoll is known by its world and the body of its chest, the one part that no other part holds, and it lives as long as its chest does.

| What a plugin wants | Functions of `Ragdolls2D` |
| --- | --- |
| Add a ragdoll | `getDefaultOptions` and `add` |
| Take a ragdoll out | `remove`, the end of its owner or the end of its world |
| Find the ragdolls of the app | `listRagdolls` for those of a world and `findOfBody` for the one that a body belongs to |
| Reach the parts | `getPart`, with the body of a part and the joint that holds it, which are 0 once they are gone, and `getMass` for the mass of the parts that are left |
| Hand a ragdoll to a script and take one from it | `getInstance` and `fromInstance`, with the registered type `Ragdoll2D` |

So a plugin that knows only the body of the arm that its ray hit takes the head off a wooden puppet:

```c
static HaylenResult puppetLoseHead(const HaylenObject* figures, const HaylenObject* links, HaylenHandle world, HaylenHandle arm, HaylenError* error) {
    const HaylenPhysics2DRagdolls2DTable* ragdolls = (const HaylenPhysics2DRagdolls2DTable*)figures->table;
    const HaylenPhysics2DJoints2DTable* joints = (const HaylenPhysics2DJoints2DTable*)links->table;
    HaylenPhysics2DRagdolls2DPartState head;
    HaylenHandle figure = 0;
    HaylenResult result = ragdolls->findOfBody(figures->self, world, arm, &figure, error);
    if (result != HAYLEN_RESULT_OK || figure == 0) {
        return result;
    }

    result = ragdolls->getPart(figures->self, world, figure, HAYLEN_PHYSICS2D_RAGDOLLS2D_PART_HEAD, &head, error);
    if (result != HAYLEN_RESULT_OK || head.joint == 0) {
        return result;
    }

    return joints->remove(links->self, world, head.joint, error);
}
```

A script receives a vehicle, a character or a ragdoll once it holds the world object of it, from `physics2d.world`, and `nil` before that. It also receives `nil` for a ragdoll that lost a part, which a plugin still reaches. The C++ code of an app hands its vehicles and characters to scripts too when it made them with `std::make_shared`.

### Force fields and occlusions of sounds from plugins

The service `haylen.physics2d.ForceFields2D` adds the force fields of `world:addForceField` for plugins, such as wind, water or a magnet, with the regions that they leave out. A field is known by the handle that `add` returns, and it goes with `remove`, with its owner or with its world.

| What a plugin wants | Functions of `ForceFields2D` |
| --- | --- |
| Add a field | `getDefaultOptions` and `add`, over a circle of `radius`, a rectangle of `size` or a polygon of `points` |
| Leave regions out | The `exclusions` of the options, the rectangles that a field never reaches, each in the space of a `body` that it moves with or in the world for the body 0 |
| Change a field | `configure`, which takes every option again and wakes the bodies in the field |
| Read a field | `getState`, with its bounds and the count of the bodies that it acts on |

This function of a plugin in C keeps the wind that the plugin added out of a cave:

```c
static HaylenResult caveShelter(const HaylenObject* service, HaylenHandle wind, HaylenVec2 cave, HaylenError* error) {
    const HaylenPhysics2DForceFields2DTable* fields = (const HaylenPhysics2DForceFields2DTable*)service->table;
    const HaylenVec2 everywhere = {8000.0F, 4000.0F};
    const HaylenVec2 inside = {600.0F, 300.0F};
    HaylenPhysics2DForceFields2DExclusion shelter;
    HaylenPhysics2DForceFields2DOptions options;
    memset(&shelter, 0, sizeof shelter);
    shelter.header.type = HAYLEN_PHYSICS2D_FORCE_FIELDS2D_EXCLUSION_TYPE;
    shelter.position = cave;
    shelter.size = inside;
    fields->getDefaultOptions(service->self, &options);
    options.kind = HAYLEN_PHYSICS2D_FORCE_FIELDS2D_KIND_WIND;
    options.size = everywhere;
    options.strength = 500.0F;
    options.exclusions = &shelter;
    options.exclusionsCount = 1;
    return fields->configure(service->self, wind, &options, error);
}
```

The service `haylen.physics2d.SoundOcclusions2D` muffles the voices that the bodies of a world hide from the listener, as `world:addSoundOcclusion` does. A plugin adds an occlusion with `add`, hands it the voices of `haylen.audio.Mixer` with `addVoice`, and reads with `getBlocked` how much of a voice is hidden, from 0 to 1. The bodies of `ignore` in its options block nothing, such as the player. A voice that ends leaves by itself, and the voices sound again as they were once the occlusion goes. In an app without the plugin `haylen.audio`, `add` fails with `unsupported`.

### One-way rules

Code that moves through a world by queries, as the character does, follows the rules of one-way platforms. The method `PhysicsWorld2D::isDroppingThrough(body)` tells whether `Body2D::dropThrough` lets a body pass every platform. The built-in backend keeps a contact with a platform only while its normal leans at least half way toward the open side of the platform, and a body starts to stand on a platform only when it is at most 0.02 meters inside it.
