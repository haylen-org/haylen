# 📖 `haylen.physics2d`

The module `haylen.physics2d` simulates 2D rigid bodies through the backend of each world, which is Box2D unless the app picks the backend of a plugin. Use it for anything that must collide, bounce, stack, hang from joints or be found with ray casts and queries, from falling crates to platformer characters and trigger zones. It also builds ropes, ragdolls, vehicles, characters, grabbers, force fields, explosions, destructible terrain, fractures and fluids. The [physics guide](../2d/physics.md) explains worlds, units, stepping, threads and sleeping, and the solutions to the problems that physics games meet most often.

```lua
local physics2d = require('haylen.physics2d')
```

## Functions

The module has these functions. Each one is described in the section of what it makes.

| Function | Returns | Section |
| --- | --- | --- |
| [`physics2d.world(world, options)`](#physics2dworldworld-options) | The physics world of a world | [World2D](#physicsworld2d) |
| [`physics2d.newCircle(radius)`](#physics2dnewcircleradius) | A circle | [CollisionShape2D](#collisionshape2d) |
| [`physics2d.newBox(size)`](#physics2dnewboxsize) | A box | [CollisionShape2D](#collisionshape2d) |
| [`physics2d.newCapsule(first, second, radius)`](#physics2dnewcapsulefirst-second-radius) | A capsule | [CollisionShape2D](#collisionshape2d) |
| [`physics2d.newSegment(first, second)`](#physics2dnewsegmentfirst-second) | A line segment | [CollisionShape2D](#collisionshape2d) |
| [`physics2d.newPolygon(points)`](#physics2dnewpolygonpoints) | A polygon | [CollisionShape2D](#collisionshape2d) |
| [`physics2d.newChain(points, options)`](#physics2dnewchainpoints-options) | A chain of segments | [CollisionShape2D](#collisionshape2d) |
| [`physics2d.newCompound(children)`](#physics2dnewcompoundchildren) | A shape made of other shapes | [CollisionShape2D](#collisionshape2d) |
| [`physics2d.newRayBatch(count)`](#physics2dnewraybatchcount) | A batch of rays | [Queries and ray casts](#queries-and-ray-casts) |
| [`physics2d.drawRay(from, to, hit, order)`](#physics2ddrawrayfrom-to-hit-order) | Nothing | [Queries and ray casts](#queries-and-ray-casts) |
| [`physics2d.fracture(body, options)`](#physics2dfracturebody-options) | The pieces of a body | [Fractures](#fractures) |
| [`physics2d.splitPolygon(shape, options)`](#physics2dsplitpolygonshape-options) | The pieces of an outline | [Fractures](#fractures) |
| [`physics2d.backends()`](#physics2dbackends) | The names of the registered backends | [Backends](#backends) |
| [`physics2d.capabilities(backend)`](#physics2dcapabilitiesbackend) | What a backend offers besides bodies | [Backends](#backends) |
| [`physics2d.category(name)`](#physics2dcategoryname) | The bit of a collision category | [Categories](#categories) |
| [`physics2d.categories()`](#physics2dcategories) | The names of the collision categories | [Categories](#categories) |
| [`physics2d.body(component)`](#physics2dbodycomponent) | A [`Body2D`](#body2d) or `nil` | [The body2d component](#the-body2d-component) |
| [`physics2d.node(body)`](#physics2dnodebody) | A [node](nodes2d.md) or `nil` | [The body2d component](#the-body2d-component) |
| [`physics2d.bodyEvents(component)`](#physics2dbodyeventscomponent) | A [`BodyEvents2D`](#bodyevents2d) | [The body2d component](#the-body2d-component) |

A vehicle, top-down vehicle, character, grabber, force field, terrain, fluid or tile collision owns what it adds to the world. The world keeps it until its `destroy`, until the body that it depends on ends or until the world ends, so it acts whether or not the app holds it. A vehicle depends on its chassis, a character on its body and a [sight](#sight2d) or a [hearing](#hearing2d) on the body that has it. Once a helper ended, its bodies are gone, its `valid` is `false` and its `destroy` does nothing.

### Units

Positions, sizes, distances and velocities are in world units, the units of the camera and of sprites, with y pointing down. Angles are in radians. Masses are in kilograms, and forces, impulses, torques and inertias combine kilograms with world units. Each world converts world units to meters for its backend with its `pixelsPerMeter` scale, so the same numbers give the same motion at every scale. The [units table](../2d/physics.md#units-and-scale) of the guide lists every quantity with an example.

### Backends

A backend is the physics engine that simulates a world. The built-in backend is `box2d`, a plugin may add another one, and the key `backend` of the `physics2d` section of `haylen.json` picks the backend of new worlds, as the [guide](../2d/physics.md#backends) explains.

#### physics2d.backends()

Returns the names of the registered backends in alphabetical order, such as `{'box2d'}`. A world takes the selected backend unless the option `backend` of [`physics2d.world`](#physics2dworldworld-options) names another, so one app simulates some worlds with one backend and others with another. Shapes serve the worlds of every backend.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

print(table.concat(physics2d.backends(), ', ')) -- acme, box2d
local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld, {backend = 'acme'})
world:addBody({shape = physics2d.newBox({32, 32})})
```

#### physics2d.capabilities(backend)

Returns a table that says what the worlds of a backend offer besides bodies, their steps and their events. The argument is the name of a backend, or nothing for the selected one, and a name that no backend has raises `No 2D physics backend is named "<name>". The registered backends are "<names>".`. The property `capabilities` of a world returns the same table for the backend of the world. The backend `box2d` offers everything. A call that needs what the backend of its world does not offer raises an error with the name of the backend, such as `The 2D physics backend "acme" simulates no joints.`.

| Field | Type | Meaning |
| --- | --- | --- |
| `joints` | boolean | Joints, ropes, bridges, ragdolls, grabbers and vehicles. |
| `rayQueries` | boolean | Ray casts, ray batches, sight, muffled noises and particles that hit the world. |
| `shapeQueries` | boolean | Shape casts, overlaps, picking, sight, explosions and grabbers. |
| `contacts` | boolean | The contacts that a body has now and the bodies in its sensors, which vehicles read. |
| `contactFilter` | boolean | [Contact rules](#contact-rules) and the contact listeners of C++. |
| `shapeParts` | boolean | Fluids, force fields, fractures, explosions, grabbers, outlines and occluders of lights. |
| `characters` | boolean | Characters. |
| `snapshots` | boolean | The state hash of a world, and its states in [`haylen.snapshots`](snapshots.md). |
| `oneWayPlatforms` | boolean | Materials with `oneWay`, and `body:dropThrough`. |
| `motionLocks` | boolean | Bodies whose rotation or axes are locked. |
| `massSettings` | boolean | A mass, a center of mass or an inertia of its own for a body. |
| `mutableCompounds` | boolean | Children that a body gains and loses. |
| `debugDrawing` | boolean | The debug drawing of the world. |

```lua
local world = physics2d.world(nodesWorld)
if world.capabilities.joints then
    world:addRope({start = {0, 0}, ['end'] = {200, 0}, segments = 12, pinStart = true})
end
```

### Categories

The `physics2d` section of `haylen.json` names the collision categories of the app in `categories`, in the order of their bits, so the options `category` and `mask` of bodies, filters and queries take their names, as the [guide](../2d/physics.md#the-section-of-haylenjson) explains.

#### physics2d.category(name)

Returns the bit of a category that `physics2d.categories` of `haylen.json` names, 1 for the first name, 2 for the second, 4 for the third and so on. A name that the list lacks raises a sentence with the names it has.

```lua
local physics2d = require('haylen.physics2d')

local player = physics2d.category('player')
```

#### physics2d.categories()

Returns the names of the categories of `physics2d.categories` in `haylen.json`, in the order of their bits.

```lua
local physics2d = require('haylen.physics2d')

print(table.concat(physics2d.categories(), ', ')) -- ground, player, ghost
```

### The body2d component

The `body2d` component of a [2D node](nodes2d.md#body2d) gives the node a rigid body in the physics world of the [world](nodes.md#world) of its tree, which [`physics2d.world`](#physics2dworldworld-options) gives. The body builds at the world position and rotation of its node, in the world units of the tree. By default a dynamic body moves its node after every update of the scene, a kinematic body moves to its node over each frame, and a static body stays where it was built. The property `sync` turns the first two the other way. A place or a turn that the app gives the node of a body that moves it, such as for a respawn, teleports the body there, which keeps its velocities. The node of a dynamic body is blended between the last two steps when the world interpolates, and only the nodes of the bodies that the last step moved are placed, so a tree of resting bodies costs nothing, as the [guide](../2d/physics.md#bodies-made-of-nodes) explains. Every change of a property builds the body again where its node stands, and a body whose node is off waits until its node turns on. The scale of the node never reaches the body.

```lua
local nodes = require('haylen.nodes')
local nodes2d = require('haylen.nodes2d')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
local tree = nodes2d.tree(nodesWorld)
local ball = tree:add({x = 100, y = 0}):addComponent('body2d', {shape = 'circle', size = {24, 24}, restitution = 0.6})
```

#### physics2d.body(component)

Returns the [`Body2D`](#body2d) that a [`Component`](nodes.md#component) of the type `body2d` built, or `nil` while it waits for a world or for its node to turn on. A component of another type raises `A body of a 2D node needs a component of the type "body2d".`.

#### physics2d.node(body)

Returns the [node](nodes2d.md) whose `body2d` component built the [`Body2D`](#body2d), such as the body that a ray hit, or `nil` for a body that the app added itself and for one that is destroyed.

```lua
local hit = world:raycast(m.ray2d({0, 0}, {1, 0}, 600))
local node = hit and physics2d.node(hit.body)
if node then
    print('The ray hit ' .. node.name)
end
```

#### physics2d.bodyEvents(component)

Returns the [`BodyEvents2D`](#bodyevents2d) of a [`Component`](nodes.md#component) of the type `body2d`, which hears what the body of the component meets. A component of another type raises `The events of a body need a component of the type "body2d".`.

#### Body2d component properties

The properties of the `body2d` component, which `node:addComponent('body2d', options)` takes and `component:set` changes. Lengths are in the world units of the tree, in the space of the node.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `type` | string | `'dynamic'` | `'static'`, `'kinematic'` or `'dynamic'`. |
| `shape` | string | `'box'` | `'circle'`, `'box'`, `'capsule'`, `'segment'`, `'polygon'` or `'chain'`. |
| `size` | Vec2 | `(32, 32)` | The size of a box, the diameter of a circle in `x`, and the diameter in `x` and the whole height in `y` of an upright capsule. |
| `points` | list of Vec2 | `{}` | The outline of a polygon or a chain, or the two ends of a segment. |
| `loop` | boolean | `false` | Whether a chain closes its outline. |
| `density`, `friction`, `restitution`, `rollingResistance`, `tangentSpeed`, `oneWay` | number, or Vec2 or nil for `oneWay` | `1`, `0.6`, `0`, `0`, `0`, `nil` | The material of the body, as the options of [`world:addBody`](#worldaddbodyoptions) describe it. |
| `category`, `mask` | list of strings or nil | the first category, every category | The names of the [categories](#categories) that the body belongs to and that it collides with. |
| `group` | integer | `0` | The collision group, whose bodies always collide when it is positive and never when it is negative. |
| `sensor` | boolean | `false` | Whether the body only detects what it overlaps. |
| `contactEvents`, `hitEvents`, `sensorEvents` | boolean | `true` | The [events](#bodyevents2d) that the body raises. |
| `persistEvents`, `sleepEvents` | boolean | `false` | Whether the body raises the events of the world that need them, [`contactPersist`](#contactpersistcontact), [`bodyWake`](#bodywakebody) and [`bodySleep`](#bodysleepbody). |
| `linearDamping`, `angularDamping` | number | `0`, `0` | How fast the motion and the turn of the body slow down. |
| `gravityScale` | number | `1` | How much gravity pulls the body. |
| `sync` | string | `'type'` | Which follows the other: `'type'` lets the type decide, `'body'` makes the node follow the body, and `'node'` makes the body move to its node through its velocities over each frame. A static body keeps `'type'`. |

Another key raises `The "body2d" component has no property "<key>".`. A damping or a gravity scale that is not finite raises a sentence such as `The property "gravityScale" of the "body2d" component takes a finite number.`, and a static body with another sync raises `The property "sync" of the "body2d" component of a static body must be "type", since a static body never moves.`. A material out of its range raises the sentence of the material, a category that `haylen.json` does not name raises the sentence of [`physics2d.category`](#physics2dcategoryname), and a shape that its properties cannot make raises `The shape of the "body2d" component does not build.` with the reason, such as `A segment takes its two ends in the property "points".`. A body that the world refuses, such as a sensor of a chain, raises `The body of the node "<path>" does not build.` with the reason in the update that builds it.

### RayDebugDraw

A `RayDebugDraw2D`, named `haylen.RayDebugDraw2D` in messages, records the casts of a world for [`world:debugDrawRays()`](#worlddebugdrawraysorder). A world creates one inside itself when `world.debugRays` becomes `true`, and drops it when it becomes `false`. The app never holds one, and the type has no members of its own. Turn recording on and off through the world.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')
local m = require('haylen.math')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
world.debugRays = true
world:raycast(m.ray2d({0, 0}, {1, 0}, 300))
world.debugRays = false
```

### Fractures

#### physics2d.fracture(body, options)

Replaces a body with one body per piece of the polygons and boxes of its shape, and returns the pieces. They keep the type, material, filter, motion, locks, events and flags of the body, so the pieces of a sensor are sensors and those of a body that is off are off. The sensor parts of a solid body do not break and go with it. The pieces are the Voronoi cells of random points inside the body, which gather around the impact point when there is one.

Cells that meet near the impact point can leave slivers thinner than the simulation of the world holds, about 0.02 meters with the backend `box2d`. They add nothing to the collision, so they are left out, and a fracture into many pieces never fails on them. A body without polygons or boxes in its shape, or whose pieces would all be slivers, stays as it is, and the function returns an empty list. The table `options` is optional, and an unknown key raises `Unknown option "<key>".`.

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `pieces` | integer | `8` | Number of cells. A value outside 1 to 1024 raises `A fracture makes from 1 to 1024 pieces.`. |
| `impact` | Vec2 | `nil` | Point in world units where the pieces get smaller. |
| `seed` | integer | `0` | Seed of the random points. |
| `minPieceArea` | number | `4` | Pieces smaller than this are dropped. |

```lua
local physics2d = require('haylen.physics2d')
local scene = require('haylen.scene')

local world, ground, crate

scene.push({
    enter = function(self)
        world = physics2d.world(scene.world(self))
        ground = world:addBody({type = 'static', position = {0, 300}, shape = physics2d.newBox({1000, 40})})
        crate = world:addBody({position = {100, -400}, shape = physics2d.newBox({64, 64})})
        world:on('hit', function(contact)
            if (contact.first == crate or contact.second == crate) and crate.valid and contact.speed > 400 then
                physics2d.fracture(crate, {pieces = 10, impact = contact.point})
            end
        end)
    end,
    fixedUpdate = function(self, step)
        world:step(step)
    end,
})
```

#### physics2d.splitPolygon(shape, options)

Splits a shape, given like the shapes of `m.polygon` of [`haylen.math`](math.md), into pieces with the options of `physics2d.fracture`, and returns them, each a list of outlines. The pieces together cover the shape. It suits breaking sprites without physics.

```lua
local physics2d = require('haylen.physics2d')

local pieces = physics2d.splitPolygon({{0, 0}, {100, 0}, {100, 100}, {0, 100}}, {pieces = 6, seed = 3})
print(#pieces)
```

## PhysicsWorld2D

A `PhysicsWorld2D`, named `haylen.PhysicsWorld2D` in messages, holds bodies, shapes and joints and moves them when the app steps it. Each [`World`](nodes.md#world) of nodes, such as the world of a scene, has at most one, which [`physics2d.world`](#physics2dworldworld-options) gives, and the world of nodes destroys it when it is destroyed itself, such as when its scene unloads. The [guide](../2d/physics.md#what-a-world-holds) explains what a world holds.

A world joins the [snapshots](snapshots.md) of a simulation as a part with `snapshots.add('physics2d', world)`, so a game that rolls back takes it back to a step and plays the steps after it again to the same state, bit for bit. The state holds every setting of the bodies and the joints, such as a shape, a material, a filter or a motor, the contact rules, and the vehicles, force fields, fluids, characters and grabbers of the world too. A restore needs the same bodies, joints and helpers that the world held when it saved, made in the same order, and raises an error otherwise. The [guide](../2d/physics.md#snapshots-and-rollback) explains what the state holds.

A world has many methods. This section describes those that step and read the world, and the other sections describe the rest:

| Topic | Members |
| --- | --- |
| Stepping and reading | [`world:step`](#worldstepdeltaseconds), [`world:wakeAll`](#worldwakeall), [`world:destroy`](#worlddestroy), [`world:newBodyList`](#worldnewbodylistbodies), [`world:readTransforms`](#worldreadtransformsbodies-buffer-first-options), [`world:writeTransforms`](#worldwritetransformsbodies-buffer-first), [`world:stats`](#worldstats), [`world:stateHash`](#worldstatehash) and [`world:debugDraw`](#worlddebugdraworder) |
| Bodies | [`world:addBody`](#worldaddbodyoptions) |
| Joints | [`world:addJoint`](#worldaddjointtype-first-second-options) |
| Characters | [`world:addCharacter`](#worldaddcharacteroptions) |
| Tiled maps | [`world:addTileCollision`](#worldaddtilecollisionmap-options) |
| Queries | [`world:queryPoint`](#worldquerypointpoint-filter), [`world:queryCircle`](#worldquerycirclecircle-filter), [`world:queryRect`](#worldqueryrectrect-filter), [`world:overlapShape`](#worldoverlapshapeshape-position-options) and [`world:pick`](#worldpickpoint-options) |
| Ray and shape casts | [`world:raycast`](#worldraycastray-filter), [`world:raycastAny`](#worldraycastanyray-filter), [`world:raycastAll`](#worldraycastallray-filter), [`world:castShape`](#worldcastshapeshape-position-motion-options), [`world:castShapeAny`](#worldcastshapeanyshape-position-motion-options), [`world:castShapeAll`](#worldcastshapeallshape-position-motion-options), [`world:bounceRay`](#worldbouncerayray-bounces-filter), [`world:rayFan`](#worldrayfanorigin-angle-spread-count-length-filter), [`world:raycastBatch`](#worldraycastbatchbatch-filter), [`world:raycastBatchAsync`](#worldraycastbatchasyncbatch-filter), [`world:predictPath`](#worldpredictpathposition-velocity-options) and [`world:debugDrawRays`](#worlddebugdrawraysorder) |
| Events | [`world:on`](#worldonevent-listener-options) with the events [`contactBegin`](#contactbegincontact), [`contactEnd`](#contactendcontact), [`hit`](#hitcontact), [`sensorBegin`](#sensorbeginevent), [`sensorEnd`](#sensorendevent) and [`jointBreak`](#jointbreakjoint-info), and their reads in one call, [`world:readContactBegins`](#worldreadcontactbeginslist), [`world:readContactEnds`](#worldreadcontactendslist), [`world:readHits`](#worldreadhitslist), [`world:readSensorBegins`](#worldreadsensorbeginslist) and [`world:readSensorEnds`](#worldreadsensorendslist) |
| Properties | [World properties](#world-properties), such as `gravity`, `subSteps` and `debugRays` |

### physics2d.world(world, options)

Returns the physics world of the [`World`](nodes.md#world) `world`, such as the world of a scene that [`scene.world`](scene.md#sceneworldscene) returns. The first call makes an empty physics world with the options, and every later call returns the same object, so the listeners and the `data` of its bodies stay. The 2D tree of the world takes it, so the [`body2d` components](#the-body2d-component) of the tree build their bodies in it. The table `options` is optional, and an unknown key raises `Unknown option "<key>".`.

Options for a world whose physics world lives raise `The world already has a 2D physics world. Destroy it with "destroy" before you give the world one with other options.`. Once [`world:destroy()`](#worlddestroy) destroyed the physics world, the next call makes a new one, such as for a level that starts over with other gravity. A world of nodes that is destroyed raises `The world is destroyed, so it holds no trees or parts anymore. Use the world of the scene that runs, or make a new one with "nodes.newWorld".`.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `gravity` | Vec2 or `{x, y}` | `{0, 980}` | Gravity in world units per second squared. |
| `backend` | string | The selected backend | The name of the [backend](#backends) that simulates the world. A name that no backend has raises `No 2D physics backend is named "<name>". The registered backends are "<names>".`. |
| `pixelsPerMeter` | number | `64` | World units in one meter of the simulation. It must be positive. |
| `subSteps` | integer | `4` | Solver sub-steps per step, from 1 to 64. More sub-steps make stacks and joints stiffer and cost more. |
| `threads` | integer | The workers of the job system, at most `4` | Threads that step the world, at least 1, of which the world uses at most 32. The [guide](../2d/physics.md#threads) explains when a world uses them. |
| `continuous` | boolean | `true` | Sweeps fast dynamic bodies against static shapes, so they never pass through thin walls and floors. The body option `bullet` extends the sweep to dynamic and kinematic shapes. |
| `sleepEnabled` | boolean | `true` | Lets bodies at rest fall asleep, which costs nothing until something wakes them. |
| `interpolate` | boolean | `false` | Records the transforms of the last two steps, so `body:renderTransform()` and `world:readTransforms()` draw bodies smoothly between fixed steps. |
| `contactSpring` | table | `{frequency = 30, damping = 10}` | The spring that pushes overlapping shapes apart. A higher `frequency`, in hertz, separates them faster and may jitter, and a lower `damping`, a ratio, separates them faster and harder. A key that the table lacks keeps its default. |
| `contactPushSpeed` | number | `3 * pixelsPerMeter` | Fastest speed in world units per second at which contacts push overlapping shapes apart, 192 at the default scale. |
| `maxLinearSpeed` | number | `400 * pixelsPerMeter` | Speed limit of every body in world units per second, 25600 at the default scale. |
| `restitutionThreshold` | number | `pixelsPerMeter` | Impacts slower than this, in world units per second, never bounce, whatever the restitution. |
| `hitThreshold` | number | `pixelsPerMeter` | Impacts slower than this, in world units per second, raise no `hit` event. |

The backend, the scale, the threads and `interpolate` stay as the world was created. Every other option is also a [world property](#world-properties) that changes while the world runs. The speeds you leave out keep the values the backend is tuned for, which for `box2d` are in meters. That is a speed limit of 400 meters per second, overlaps pushed apart at up to 3 meters per second, and bounces and hits from 1 meter per second.

A scale that is not positive, a sub-step count outside 1 to 64 or fewer than one thread raise `A physics world needs positive pixels per meter, from 1 to 64 sub-steps and at least one thread.`. The backend `box2d` holds a limited number of worlds at once, 128 by default, as Box2D does. A world beyond them raises `Too many physics worlds exist at once to create another one.`.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')
local scene = require('haylen.scene')

scene.push({
    load = function(self)
        local world = physics2d.world(scene.world(self), {gravity = {0, 1200}, pixelsPerMeter = 32, subSteps = 8})
        local space = physics2d.world(nodes.newWorld({owner = self}), {gravity = {0, 0}, threads = 1, sleepEnabled = false})
        local arena = physics2d.world(nodes.newWorld({owner = self}), {interpolate = true, maxLinearSpeed = 6000, hitThreshold = 200})
        print(world.subSteps, space.threads, arena.interpolate)
    end,
})
```

### world:step(deltaSeconds)

Advances the simulation by `deltaSeconds`, then calls the event callbacks for the contacts, hits, sensor overlaps and broken joints of this step. Call it from the `fixedUpdate` callback of a scene, with the length of the fixed step. The [guide](../2d/physics.md#what-one-step-does) lists what one step does, in order. An error raised by a callback propagates out of `world:step()`. A time that is negative or not finite raises `A step of a 2D physics world takes a time of zero seconds or more.`.

```lua
local physics2d = require('haylen.physics2d')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local world, ground, crate

scene.push({
    enter = function(self)
        world = physics2d.world(scene.world(self))
        ground = world:addBody({type = 'static', position = {0, 200}, shape = physics2d.newBox({800, 40})})
        crate = world:addBody({position = {0, -200}, shape = physics2d.newBox({48, 48}), density = 2, friction = 0.4})
        self.camera = graphics2d.newCamera()
    end,
    fixedUpdate = function(self, step)
        world:step(step)
    end,
    render = function(self)
        graphics2d.beginWorld(self.camera)
        graphics2d.drawRect({crate.x - 24, crate.y - 24, 48, 48}, '#FFC08040')
        world:debugDraw({layer = 10})
    end,
})
```

### world:addStepHook(phase, hook, options)

Adds a function that `world:step` calls in every step with the time of the step, and returns its [`Connection`](signal.md#connection), whose `disconnect()` takes the function out again. A hook of the phase `'before'` runs before the world advances, where forces apply, and a hook of `'after'` runs once the world advanced, before the event callbacks of the step. A hook runs once for each step, never once for each body, so a hook that acts on many bodies at once suits Lua, and a helper that acts on every body each step, such as a [force field](#forcefield2d), runs in C++. The table `options` takes `owner`, and a hook ends with its owner, or with the default owner without one. A hook may add and remove hooks and destroy the world, which ends the step, and each phase runs the hooks it held when it began, except those that ended since. A phase that is neither raises a bad argument error with `unknown value`.

```lua
world:addStepHook('before', function(seconds)
    for _, balloon in ipairs(balloons) do
        balloon:applyForce({0, -balloon.mass * 400})
    end
end, {owner = self})
```

### world:wakeAll()

Wakes every sleeping body of the world. Use it for changes that the world does not notice by itself, such as a rule of the app that a contact listener decides by. Writing `world.gravity` or `world.contactRules`, and turning `world.sleepEnabled` off, already wake every body.

```lua
local physics2d = require('haylen.physics2d')
local input = require('haylen.input')
local scene = require('haylen.scene')

local world

scene.push({
    enter = function(self)
        world = physics2d.world(scene.world(self))
    end,
    update = function(self, dt)
        if input.keyPressed('r') then
            world:wakeAll()
        end
    end,
    fixedUpdate = function(self, step)
        world:step(step)
    end,
})
```

### world:destroy()

Destroys the world at once with all its bodies, joints and helpers, and lets its event callbacks and the `data` of its bodies go. The [physics drawing](debug.md#drawings) stops showing it in the same frame. Call it before the app gives the same world a new physics world, such as a level that starts over, since [`physics2d.world`](#physics2dworldworld-options) makes a new one only once the old one is destroyed. Destroying a world twice does nothing.

After it, `world.destroyed` is `true`, and every other method and property of the world raises `The physics world was destroyed.`. The bodies and joints of the world report `valid` as `false`, and their other members raise `The physics world of the body was destroyed.` or `The physics world of the joint was destroyed.`. Their `destroy` methods do nothing. A helper of the world, such as a vehicle or a terrain, ends with it, so its `valid` is `false` and its other members raise that it was destroyed. Making a helper for the world raises `The physics world was destroyed.`.

```lua
local physics2d = require('haylen.physics2d')
local scene = require('haylen.scene')

local Level = {}

function Level:build()
    if self.world then
        self.world:destroy()
    end
    self.world = physics2d.world(scene.world(self))
    local ground = self.world:addBody({type = 'static', position = {0, 300}, shape = physics2d.newBox({800, 40})})
end

function Level:startOver()
    self:build()
end
```

### world:newBodyList(bodies)

Returns a new [`BodyList2D`](#bodylist2d) of the world, filled with the bodies of the Lua array `bodies` in order, or empty without it. The calls `world:readTransforms` and `world:writeTransforms` take such a list.

```lua
local crates = world:newBodyList()
crates:add(world:addBody({shape = box, position = {0, 200}}))
```

### world:readTransforms(bodies, buffer, first, options)

Copies the `x`, `y` and `rotation` of every body of the [`BodyList2D`](#bodylist2d) `bodies` into a float buffer of [`haylen.collections`](collections.md#float-buffers). It writes three values for each body, in order, from the position `first`, which defaults to 1. Together with `SpriteBatch2D:writeFields` of [`haylen.graphics2d`](graphics2d.md), it keeps thousands of sprites on their bodies with two calls a frame, instead of one property read per body.

The table `options` is optional. With `interpolated` set to `true`, a world created with `interpolate` gives each body between its transforms of the last two steps. It blends them by [`haylen.interpolation()`](haylen.md#hayleninterpolation), like [`body:renderTransform()`](#bodyrendertransform).

These errors can happen:

- A list of another world raises `This list of bodies belongs to another 2D physics world.`.
- A body of the list that was destroyed raises `Body transforms need live bodies of this world.`.
- A buffer without three values for each body from `first` raises `Body transforms take three floats for each body.`.
- A `first` outside the buffer raises a bad argument error with `the first position is outside the buffer`.
- An `interpolated` read in a world without interpolation raises `Only a world created with interpolation blends the transforms of its bodies.`.

```lua
local collections = require('haylen.collections')
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')
local physics2d = require('haylen.physics2d')
local scene = require('haylen.scene')

local world, crates, count, ground, transforms, fields, batch

scene.push({
    enter = function(self)
        world = physics2d.world(scene.world(self), {interpolate = true})
        crates, count = world:newBodyList(), 500
        for index = 1, count do
            crates:add(world:addBody({position = {math.random(100, 1800), math.random(-2000, 0)}, shape = physics2d.newBox({16, 16})}))
        end
        ground = world:addBody({type = 'static', position = {960, 1060}, shape = physics2d.newBox({1920, 40})})

        transforms = collections.newFloatBuffer(count * 3)
        fields = {'x', 'y', 'rotation'}
        batch = graphics2d.newSpriteBatch(graphics.whiteTexture())
        batch:resize(count, {width = 16, height = 16, color = '#FFB07040'})
    end,
    fixedUpdate = function(self, step)
        world:step(step)
    end,
    update = function(self, dt)
        world:readTransforms(crates, transforms, 1, {interpolated = true})
        batch:writeFields(transforms, fields)
    end,
    render = function(self)
        graphics2d.beginScreen()
        batch:draw()
    end,
})
```

### world:writeTransforms(bodies, buffer, first)

Moves every body of the [`BodyList2D`](#bodylist2d) `bodies` to the `x`, `y` and `rotation` that the buffer holds for it, three values for each body from the position `first`. It works like setting the transform of each body in turn. It suits kinematic bodies that follow positions the app computes in bulk. It raises the errors of `world:readTransforms()`.

```lua
local collections = require('haylen.collections')
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld, {gravity = {0, 0}})
local platforms = world:newBodyList({world:addBody({type = 'kinematic'}), world:addBody({type = 'kinematic'})})
local transforms = collections.newFloatBuffer(6)
transforms:set(1, {200, 400, 0, 600, 400, 0.2})
world:writeTransforms(platforms, transforms)
print(platforms[2].position.x) -- 600.0
```

### world:stats()

Returns a table with the counts of the world and the times, in seconds, of the parts of its last step. A debug panel shows them while you tune a scene.

| Field | Meaning |
| --- | --- |
| `bodies` | Bodies in the world. |
| `activeBodies` | Bodies that are awake. |
| `shapes` | Parts of the shapes of every body, one for each circle, box, capsule, segment, convex piece of a polygon and segment of a chain. |
| `contacts` | Contacts that the simulation tracks between shapes whose bounds overlap, touching or not. |
| `joints` | Joints in the world. |
| `islands` | Islands, the groups of bodies joined by contacts and joints that sleep and wake together. |
| `stepTime` | Seconds that the whole step of the simulation took. |
| `collideTime` | Seconds spent finding and updating contacts. |
| `solveTime` | Seconds spent solving contacts and joints and moving the bodies. |
| `continuousTime` | Seconds of the solve spent sweeping bullets. |
| `sleepTime` | Seconds of the solve spent putting islands to sleep. |
| `hookTime` | Seconds that the vehicles, force fields and fluids of the world took in the step, outside the step of the simulation. |

```lua
local physics2d = require('haylen.physics2d')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local world

scene.push({
    enter = function(self)
        world = physics2d.world(scene.world(self))
    end,
    fixedUpdate = function(self, step)
        world:step(step)
    end,
    render = function(self)
        local stats = world:stats()
        graphics2d.beginScreen()
        graphics2d.drawText(nil, string.format('Bodies %d, awake %d, step %.2f ms', stats.bodies, stats.activeBodies, stats.stepTime * 1000), 40, 40, {size = 28})
    end,
})
```

### world:stateHash()

Returns an integer hash of the whole world, bit for bit: the position, rotation, velocities and sleep of every body in the order of their ids, the time it still drops through one-way platforms, the load of every joint, and what every vehicle, character, force field, fluid and grabber keeps besides them, such as its input, its target and the settings that change while it runs. A setting of a body, such as its friction, shows in the hash with the first step that it changes. Two runs that should match compare one number, such as a replay and its recording, the same world on another number of threads, or the worlds of two players of a match on different platforms, since the same steps give the same hash everywhere.

```lua
local physics2d = require('haylen.physics2d')
local scene = require('haylen.scene')

local world, ball, steps

scene.push({
    enter = function(self)
        world = physics2d.world(scene.world(self))
        ball = world:addBody({position = {0, 0}, shape = physics2d.newCircle(10)})
        steps = 0
    end,
    fixedUpdate = function(self, step)
        world:step(step)
        steps = steps + 1
        if steps == 60 then
            print('State after one second', world:stateHash())
        end
    end,
})
```

### world:debugDraw(order)

Draws the outlines of every shape and joint, and the contact points, of the world on the current canvas. The lines keep the same width on the screen at any zoom, which helps while you tune collisions. Call it from the `render` callback of a scene, after `graphics2d.beginWorld()`. The optional table `order` takes the `layer`, `depth` and `blend` fields of [`haylen.graphics2d`](graphics2d.md). The `physics` [debug drawing](debug.md#drawings) draws every live physics world this way, in every world canvas, without a call.

```lua
local physics2d = require('haylen.physics2d')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local world, ball

scene.push({
    enter = function(self)
        world = physics2d.world(scene.world(self))
        ball = world:addBody({position = {0, 0}, shape = physics2d.newCircle(20)})
        self.camera = graphics2d.newCamera()
    end,
    fixedUpdate = function(self, step)
        world:step(step)
    end,
    render = function(self)
        graphics2d.beginWorld(self.camera)
        world:debugDraw({layer = 100})
    end,
})
```

### World properties

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `gravity` | Vec2 | read and write | Gravity in world units per second squared. Writing takes a `Vec2` or a table `{x, y}` and wakes every body. |
| `contactRules` | table | read and write | The [contact rules](#contact-rules) of the world, which keep pairs of categories and groups apart and change the materials of contacts. |
| `backend` | string | read | The name of the [backend](#backends) that simulates the world. |
| `capabilities` | table | read | What the backend of the world offers, as [`physics2d.capabilities`](#physics2dcapabilitiesbackend) describes. |
| `destroyed` | boolean | read | Whether [`world:destroy()`](#worlddestroy) ended the world. |
| `bodyCount` | integer | read | Number of bodies in the world. |
| `activeBodyCount` | integer | read | Number of bodies that are awake. |
| `pixelsPerMeter` | number | read | The scale the world was created with. |
| `threads` | integer | read | The threads that step the world, 1 on the web. |
| `interpolate` | boolean | read | Whether the world records the transforms of its bodies for interpolation. |
| `subSteps` | integer | read and write | Solver sub-steps per step, from 1 to 64. |
| `continuous` | boolean | read and write | Whether fast dynamic bodies sweep against static shapes. |
| `sleepEnabled` | boolean | read and write | Whether bodies fall asleep at rest. Turning it off wakes every body. |
| `maxLinearSpeed` | number | read and write | Speed limit of every body in world units per second. |
| `contactSpring` | table | read and write | The spring that pushes overlapping shapes apart, `{frequency, damping}`, both above 0. A read returns a copy, and a table that lacks a key keeps the value of the world. |
| `contactPushSpeed` | number | read and write | Fastest speed in world units per second at which contacts push overlapping shapes apart. |
| `restitutionThreshold` | number | read and write | Slowest impact speed in world units per second that bounces. |
| `hitThreshold` | number | read and write | Slowest impact speed in world units per second that raises the `hit` event. |
| `debugRays` | boolean | read and write | While `true`, the world records every ray and shape cast for [`world:debugDrawRays()`](#worlddebugdrawraysorder). |

These errors can happen:

- A count outside 1 to 64 raises `A physics world takes from 1 to 64 sub-steps.`.
- A speed that is negative or not finite raises `A physics speed needs to be finite and zero or more.`.
- A gravity with a part that is not finite raises `The gravity of a 2D physics world must be a vector of two finite numbers.`.
- A contact stiffness that is not positive raises `A physics world needs a positive contact stiffness.`.
- A contact damping ratio that is not positive raises `A physics world needs a positive contact damping ratio.`.
- A callback that is not a function or `nil` raises a bad argument error, and so does reading or writing an unknown property.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
world.gravity = {0, -400}
world.subSteps = 8
world.maxLinearSpeed = 8000
world.contactSpring = {frequency = 40}
world.hitThreshold = 300
print(world.gravity.x, world.gravity.y, world.bodyCount, world.activeBodyCount, world.pixelsPerMeter, world.threads)
```

### Queries and ray casts

A world answers questions about what lies where. Queries find the bodies at a point, in a circle, in a rectangle or under a shape. Ray casts find what a [`Ray2D`](math.md#ray2d) of [`haylen.math`](math.md) hits, and shape casts find what a shape that moves hits. None of them change the world. The [guide](../2d/physics.md#finding-bodies) says which one to use for what.

Every query and cast takes points as a `Vec2` or a table `{x, y}`. A point must hold finite numbers within a hundred kilometers of the origin, which is `100000 * pixelsPerMeter` world units, because a world holds no body past that. A point outside raises `The <what> of a 2D physics query must be a point of finite numbers within the hundred kilometers around the origin that a 2D world holds.`, where `<what>` names the point, such as `origin`, `center`, `corner`, `position` or `point`.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')
local m = require('haylen.math')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld, {gravity = {0, 0}})
local wall = world:addBody({type = 'static', position = {300, 0}, shape = physics2d.newBox({20, 400})})

local hit = world:raycast(m.ray2d({0, 0}, {1, 0}))
local under = world:queryPoint({300, 0})
print(hit.point, hit.body == wall, under[1] == wall)
```

#### Hit tables

Every ray cast and shape cast returns its hits as tables with these fields.

| Field | Type | Meaning |
| --- | --- | --- |
| `point` | Vec2 | Where the cast met the surface of the body. |
| `normal` | Vec2 | The normal of the surface at the point, a vector of length 1 that faces the side the cast came from. It is zero for a shape cast that starts overlapping the body. |
| `distance` | number | How far the cast traveled to the point, in world units. |
| `fraction` | number | The distance as a share of the length of the ray or of the motion of the shape, from 0 at the start to 1 at the end. It is 0 for a ray without end. |
| `body` | Body2D | The body the cast hit. |
| `shape` | integer or nil | The index of the child of the compound of the body that the cast hit, counted from 1, or `nil` for a body whose shape is not a compound. |

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')
local m = require('haylen.math')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld, {gravity = {0, 0}})
local tank = world:addBody({position = {200, 0}, shape = physics2d.newCompound({
    {shape = physics2d.newBox({60, 30})},
    {shape = physics2d.newCircle(10), position = {-40, 0}},
})})

local hit = world:raycast(m.ray2dBetween({0, 0}, {400, 0}))
if hit and hit.body == tank and hit.shape == 2 then
    print('The shot hit the fuel drum at', hit.point, 'after', hit.distance, 'units.')
end
```

#### Query filters

Every query and cast takes an optional filter table, or an options table that holds the same keys. An unknown key raises `Unknown option "<key>".`.

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `mask` | integer or list | every category | The categories the query finds. A part of a body is found when its category shares a bit with the mask, whatever the mask of the part. The value is the name of a [category](#categories), a whole number of 32 bits, from `0` to `0xFFFFFFFF`, or a list of both, which the query joins into one mask. Another value raises `The option "mask" of a 2D physics query takes the names of categories or whole numbers of 32 bits.`. |
| `sensors` | boolean | `false` | Finds sensors too. Without it, queries and casts pass through sensor bodies and the sensor children of compounds, so a trigger zone never blocks a shot. |
| `ignore` | Body2D or list | none | A body, or a list of bodies, that the query never finds, such as the character that casts the ray. Each one must be a live body of the world, or the query raises `The bodies that a 2D physics query ignores must be live bodies of its world.`. Another value raises `The option "ignore" of "<function>" is invalid: table expected, got <type>.`. |
| `accept` | function | none | Casts only. The cast calls it with each [hit table](#hit-tables) that passes the other keys, in order from the start of the cast. A `true` result takes the hit, and another result skips it and keeps looking, such as a shot that passes through glass. It runs after the cast left the simulation, so it may run any code, even code that changes the world. An error raised by it propagates out of the cast. A value that is not a function raises `The option "accept" of "<function>" is invalid: function expected, got <type>.`. The queries, `world:pick`, `world:overlapShape`, `world:raycastBatch` and `world:predictPath` do not take it. |

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')
local m = require('haylen.math')

local kWalls, kGlass, kEnemies, kHeroes = 1, 2, 4, 8
local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld, {gravity = {0, 0}})
local hero = world:addBody({position = {0, 0}, shape = physics2d.newCircle(16), category = kHeroes})
local glass = world:addBody({type = 'static', position = {100, 0}, shape = physics2d.newBox({10, 200}), category = kGlass})
local wall = world:addBody({type = 'static', position = {200, 0}, shape = physics2d.newBox({20, 200}), category = kWalls})
local enemy = world:addBody({position = {150, 120}, shape = physics2d.newCircle(10), category = kEnemies})

local ray = m.ray2d({0, 0}, {1, 0})
local blocked = world:raycast(ray, {mask = {kWalls, kGlass}, ignore = hero})
local shot = world:raycast(ray, {ignore = hero, accept = function(hit)
    return hit.body ~= glass
end})
local seen = world:queryCircle({center = {0, 0}, radius = 200}, {mask = kEnemies, ignore = hero})
print(blocked.body == glass, shot.body == wall, #seen) -- true true 1
```

#### Result lists

The queries and the casts that find many hits return a list. Each of them takes `results` as a key of its filter or its options, a table that the call fills from index 1 and clears past the last entry it wrote, and returns it. So a loop that queries in every frame reuses one list instead of making a new one in each call.

```lua
local physics2d = require('haylen.physics2d')
local scene = require('haylen.scene')

local world, barrel

scene.push({
    enter = function(self)
        world = physics2d.world(scene.world(self), {gravity = {0, 0}})
        barrel = world:addBody({position = {30, 0}, shape = physics2d.newCircle(12)})
        self.nearby = {}
        self.filter = {results = self.nearby}
    end,
    update = function(self, dt)
        world:queryCircle({center = {0, 0}, radius = 80}, self.filter)
        print(#self.nearby)
    end,
})
```

#### world:queryPoint(point, filter)

Returns a list of the bodies with a part that holds `point`, each once. The optional filter is a [query filter](#query-filters) without `accept`, and with the key `results`, a [result list](#result-lists). Segments and chains have no inside. So a point inside the area that a chain loop outlines finds nothing, such as inside a merged region of [Tiled collision](#tilecollision2d).

```lua
local physics2d = require('haylen.physics2d')
local graphics2d = require('haylen.graphics2d')
local input = require('haylen.input')
local scene = require('haylen.scene')

local world, button

scene.push({
    enter = function(self)
        world = physics2d.world(scene.world(self), {gravity = {0, 0}})
        button = world:addBody({type = 'static', position = {0, 0}, shape = physics2d.newBox({100, 40})})
        self.camera = graphics2d.newCamera()
    end,
    update = function(self, dt)
        if input.mousePressed() then
            local x, y = self.camera:screenToWorld(input.mousePosition())
            print(world:queryPoint({x, y})[1] == button)
        end
    end,
})
```

#### world:queryCircle(circle, filter)

Returns a list of the bodies with a part that overlaps the circle, each once, such as the bodies in the blast of a bomb. The circle is a table `{center = point, radius = r}` or `{point, r}`. The optional filter is a [query filter](#query-filters) without `accept`, and with the key `results`, a [result list](#result-lists). A radius that is negative, not finite or longer than a hundred kilometers raises `The radius of a 2D physics query must be a number from 0 to a hundred kilometers.`.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
local barrel = world:addBody({position = {30, 0}, shape = physics2d.newCircle(12)})

-- Pushes every dynamic body caught in an explosion away from its center.
local center = {0, 0}
for _, body in ipairs(world:queryCircle({center = center, radius = 80})) do
    if body.type == 'dynamic' then
        body:applyImpulse({(body.x - center[1]) * body.mass * 5, (body.y - center[2]) * body.mass * 5})
    end
end
```

#### world:queryRect(rect, filter)

Returns a list of the bodies with a part whose bounding box overlaps `rect`, each once. The rectangle is a `Rect2D` or a table `{x, y, width, height}`. The optional filter is a [query filter](#query-filters) without `accept`, and with the key `results`, a [result list](#result-lists). Only the bounding boxes of the parts answer it, so it costs the least of the queries, and it also finds bodies near the rectangle whose shapes stay outside it, such as a round or rotated shape. Check the result further when exact overlap matters, or use `world:overlapShape` with a box. A negative width or height raises `The rectangle of a 2D physics query must have a width and a height of zero or more. Make it with "fromMinMax" of "haylen.math" from two corners in any order.`. So build a rectangle that the player dragged up or to the left with `m.rect2dFromMinMax(dragStart:min(dragEnd), dragStart:max(dragEnd))` of [`haylen.math`](math.md) before the query.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
local rock = world:addBody({type = 'static', position = {50, 50}, shape = physics2d.newCircle(10)})

for _, body in ipairs(world:queryRect({0, 0, 100, 100})) do
    print(body == rock)
end
```

#### world:overlapShape(shape, position, options)

Returns a list of the bodies that a [`CollisionShape2D`](#collisionshape2d) overlaps where it stands at `position`, each once, such as the bodies in the swing of a sword. A compound overlaps with every child, and a chain with each of its segments. The optional table `options` takes `rotation`, the turn of the shape in radians, `0` by default, and the keys of a [query filter](#query-filters) without `accept`, and with the key `results`, a [result list](#result-lists). A rotation that is not finite raises `The rotation of a 2D physics query must be a finite number of radians.`.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld, {gravity = {0, 0}})
local hero = world:addBody({position = {0, 0}, shape = physics2d.newCircle(16)})
local goblin = world:addBody({position = {50, 0}, shape = physics2d.newCircle(12)})

local swing = physics2d.newBox({60, 12})
for _, body in ipairs(world:overlapShape(swing, {30, 0}, {rotation = 0.2, ignore = hero})) do
    print(body == goblin) -- true
end
```

#### world:pick(point, options)

Returns the list of bodies under or near `point`, each once and nearest first. This is how a click or a tap selects bodies: [`camera:screenToWorld`](graphics2d.md#camerascreentoworldx-y) turns the pointer position of [`haylen.input`](input.md) into the world point first.

The optional table `options` takes `radius`, the distance in world units around the point within which bodies count, 0 by default, the keys of a [query filter](#query-filters) without `accept` and `results`, a [result list](#result-lists). So a finger finds thin and small bodies near it, and a radius of design units divided by the zoom of the camera keeps the same reach on the screen at every zoom. Bodies that hold the point come first, then the others by their distance from it. The key `results` of the options is a [result list](#result-lists). A radius that is negative, not finite or longer than a hundred kilometers raises `The radius of a 2D physics query must be a number from 0 to a hundred kilometers.`.

```lua
local physics2d = require('haylen.physics2d')
local graphics2d = require('haylen.graphics2d')
local input = require('haylen.input')
local scene = require('haylen.scene')

local world, crate, rod, camera

scene.push({
    enter = function(self)
        world = physics2d.world(scene.world(self), {gravity = {0, 0}})
        crate = world:addBody({position = {0, 0}, shape = physics2d.newBox({60, 60})})
        rod = world:addBody({position = {200, 0}, shape = physics2d.newBox({4, 200})})
        camera = graphics2d.newCamera()
    end,
    update = function(self, dt)
        if input.mousePressed() then
            local x, y = camera:screenToWorld(input.mousePosition())
            local picked = world:pick({x, y}, {radius = 16 / camera.zoom.x})
            if picked[1] then
                print('Picked', picked[1] == crate, picked[1] == rod)
            end
        end
    end,
})
```

#### world:raycast(ray, filter)

Casts a [`Ray2D`](math.md#ray2d) and returns the closest [hit](#hit-tables) that passes the filter, or `nil` when the ray hits nothing. The optional filter is a [query filter](#query-filters). A ray passes through sensors unless the filter sets `sensors`. A ray that starts inside a part of a body does not hit that part, a ray of length zero hits nothing, and a ray without end reaches as far as the world holds bodies. A ray sees a chain only from the side the chain collides on. A ray whose direction does not have a length of one raises `The direction of the ray of a 2D physics query must have a length of one. Make the ray with "ray2d" of "haylen.math", which scales its direction.`, and a length that is negative or not a number raises `The length of the ray of a 2D physics query must be a number of zero or more, or "math.huge" for a ray without end.`.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')
local m = require('haylen.math')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
local wall = world:addBody({type = 'static', position = {300, 0}, shape = physics2d.newBox({20, 400})})

local hit = world:raycast(m.ray2d({0, 0}, {1, 0}, 600))
if hit then
    print(hit.point, hit.normal, hit.fraction, hit.distance, hit.body == wall)
end
```

#### world:raycastAny(ray, filter)

Casts a ray like `world:raycast` and returns the first hit it finds, or `nil`. That hit is not always the closest one, and the cast stops at it, so it costs less. Use it where only the question matters, such as whether a guard sees the player: the line between them is clear when the ray from one to the other hits nothing. Give the characters their own categories and leave them out of the mask, or name them in `ignore`, so they do not block their own sight. With `accept`, it returns the first hit in order from the start of the ray that the function takes.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')
local m = require('haylen.math')

local kWalls = 2
local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld, {gravity = {0, 0}})
local wall = world:addBody({type = 'static', position = {100, 0}, shape = physics2d.newBox({20, 60}), category = kWalls})

local blocked = world:raycastAny(m.ray2dBetween({0, 0}, {200, 0}), {mask = kWalls}) ~= nil
local clear = world:raycastAny(m.ray2dBetween({0, 100}, {200, 100}), {mask = kWalls}) == nil
print(blocked, clear) -- true true
```

#### world:raycastAll(ray, filter)

Casts a ray like `world:raycast` and returns the list of every hit that passes the filter, in order from the start of the ray, such as the walls that a bullet passes through. Hits at the same distance keep one order on every run. The list is empty when the ray hits nothing. The key `results` of the options is a [result list](#result-lists). A shot that pierces a number of targets takes the first entries of the list.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')
local m = require('haylen.math')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
for index = 1, 5 do
    local post = world:addBody({type = 'static', position = {index * 100, 0}, shape = physics2d.newBox({10, 100})})
end

local hits = world:raycastAll(m.ray2dBetween({0, 0}, {600, 0}))
for index = 1, math.min(#hits, 2) do
    print('The shot pierces a post at', hits[index].point)
end
```

#### world:castShape(shape, position, motion, options)

Moves a [`CollisionShape2D`](#collisionshape2d) from `position` by the vector `motion` and returns its closest [hit](#hit-tables), or `nil`. The shape stops at `position + motion * hit.fraction`, where it touches. A shape that overlaps a body where it starts hits it at the fraction 0 with a zero normal, and a shape that does not move hits nothing. A compound casts every child in its place, and a chain casts each of its segments. Use it for thick bullets, character probes and anything wider than a ray.

The optional table `options` takes `rotation`, the turn of the shape in radians, `0` by default, and the keys of a [query filter](#query-filters) with `accept`. A rotation that is not finite raises `The rotation of a 2D physics query must be a finite number of radians.`, and a motion that is not finite or longer than two hundred kilometers raises `The motion of a shape of a 2D physics query must be a vector of finite numbers no longer than two hundred kilometers.`.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld, {gravity = {0, 0}})
local wall = world:addBody({type = 'static', position = {300, 0}, shape = physics2d.newBox({20, 400})})

local ball = physics2d.newCircle(16)
local hit = world:castShape(ball, {0, 0}, {600, 0})
print(hit.distance, hit.point, hit.normal)

local crate = world:castShape(physics2d.newBox({40, 40}), {0, 0}, {600, 0}, {rotation = 0.3})
print(crate.fraction)
```

#### world:castShapeAny(shape, position, motion, options)

Moves a shape like `world:castShape` and returns the first hit it finds, or `nil`, which is not always the closest one and costs less, such as a check whether a box fits through a gap.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld, {gravity = {0, 0}})
local wall = world:addBody({type = 'static', position = {300, 0}, shape = physics2d.newBox({20, 400})})

local blocked = world:castShapeAny(physics2d.newCapsule({0, -20}, {0, 20}, 8), {0, 0}, {600, 0}) ~= nil
print(blocked) -- true
```

#### world:castShapeAll(shape, position, motion, options)

Moves a shape like `world:castShape` and returns the list of every hit, in order from where it starts, with one hit for each part of each body it meets. The key `results` of the options is a [result list](#result-lists).

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld, {gravity = {0, 0}})
for index = 1, 3 do
    local post = world:addBody({type = 'static', position = {index * 100, 0}, shape = physics2d.newBox({10, 100})})
end

local wedge = physics2d.newPolygon({{0, -20}, {30, 0}, {0, 20}})
for _, hit in ipairs(world:castShapeAll(wedge, {0, 0}, {400, 0})) do
    print(hit.distance)
end
```

#### world:bounceRay(ray, bounces, filter)

Follows a [`Ray2D`](math.md#ray2d) that reflects off every shape it hits, for at most `bounces` reflections, like a laser between mirrors or a ricocheting bullet. The whole path is as long as the ray. It returns two values: the list of the [hits](#hit-tables) where it bounced, in order, and the `Vec2` where the path ends. The `distance` and `fraction` of each hit measure the whole path up to that bounce. A hit with a zero normal ends the path. The optional filter is a [query filter](#query-filters).

A ray without end raises a bad argument error with `the ray must have an end`, and a bounce count outside 0 to 1024 raises `A bouncing ray takes from 0 to 1024 bounces.`.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')
local m = require('haylen.math')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld, {gravity = {0, 0}})
local left = world:addBody({type = 'static', position = {-200, 0}, shape = physics2d.newBox({20, 800})})
local right = world:addBody({type = 'static', position = {200, 0}, shape = physics2d.newBox({20, 800})})

local hits, finish = world:bounceRay(m.ray2d({0, 0}, {1, 0.5}, 2000), 3)
for index, hit in ipairs(hits) do
    print(index, hit.point, hit.distance)
end
print('The laser ends at', finish)
```

#### world:rayFan(origin, angle, spread, count, length, filter)

Casts `count` rays of `length` world units from `origin`, spread evenly across an arc of `spread` radians centered on `angle`, like a cone of vision or a shotgun blast. It returns a list with one entry per ray, in order of increasing angle. Each entry is the [hit](#hit-tables) of that ray, or `false` when it hit nothing. A single ray points along `angle`. The optional filter is a [query filter](#query-filters). A length that is not finite raises a bad argument error with `the length must be finite`, and more than 65536 rays raise `A fan casts at most 65536 rays.`.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld, {gravity = {0, 0}})
local rock = world:addBody({type = 'static', position = {200, 0}, shape = physics2d.newCircle(40)})

local fan = world:rayFan({0, 0}, 0, math.rad(60), 7, 400)
for index, hit in ipairs(fan) do
    print(index, hit and hit.distance or 'clear')
end
```

#### world:raycastBatch(batch, filter)

Casts every ray of a [`RayBatch2D`](#raybatch2d) and keeps the closest hit of each one in the batch. The rays spread over the workers of the job system of the world, and the frame thread takes its share. Thousands of rays per frame, such as the sensors of many agents or the lines of a lidar effect, cost a fraction of separate `world:raycast` calls. Once the batch has grown, it reuses its buffers.

The optional filter is a [query filter](#query-filters) without `accept`, which the workers cannot run, so the key `accept` raises `Unknown option "accept".`. Every ray must be a valid ray, as for `world:raycast`, or the cast raises the same errors. The batch keeps the world alive for `batch:hit` and `batch:body`.

```lua
local collections = require('haylen.collections')
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld, {gravity = {0, 0}})
for _, wall in ipairs({{0, -300, 620, 20}, {0, 300, 620, 20}, {-300, 0, 20, 620}, {300, 0, 20, 620}}) do
    local body = world:addBody({type = 'static', position = {wall[1], wall[2]}, shape = physics2d.newBox({wall[3], wall[4]})})
end

local batch = physics2d.newRayBatch(360)
local rays = collections.newFloatBuffer(batch.size * 5)
local hits = collections.newFloatBuffer(batch.size * 6)
for index = 0, batch.size - 1 do
    local angle = math.rad(index)
    rays:set(index * 5 + 1, 0, 0, math.cos(angle), math.sin(angle), 1000)
end
batch:writeRays(rays)
world:raycastBatch(batch)
batch:readHits(hits)

print(hits[1], hits[2], batch:body(1).type)
```

#### world:raycastBatchAsync(batch, filter)

Casts a [`RayBatch2D`](#raybatch2d) on the workers of the job system while the frames go on and returns a promise that resolves with the batch once every ray is cast. Until then the batch takes no change and holds no hits. A call that changes the world, such as a step, first finishes the casts, so the batch always sees the world as it was when the call began. The filter is the one of [`world:raycastBatch`](#worldraycastbatchbatch-filter), and it also takes two keys of the call:

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `owner` | table or userdata | the [default owner](events.md#owners) | Gives the call up when the owner ends first. The promise then rejects with the code `cancelled`, which never stops the app. |
| `cancel` | `Cancellation` | none | Gives the call up when [`haylen.newCancellation`](haylen.md#haylennewcancellation) cancels it first, as the owner does. |

A world destroyed before the casts reach the frame thread rejects the promise with the code `cancelled` and `The call "world:raycastBatchAsync" was cancelled because its world was destroyed.`, since the hits name bodies of a world that is gone.

```lua
local async = require('async')
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld, {gravity = {0, 0}})
world:addBody({type = 'static', position = {200, 0}, shape = physics2d.newBox({20, 400})})
local lidar = physics2d.newRayBatch(90)
for index = 1, lidar.size do
    local angle = math.rad(index * 2 - 90)
    lidar:setRay(index, require('haylen.math').ray2d({0, 0}, {math.cos(angle), math.sin(angle)}, 1000))
end

async.spawn(function()
    local cast = world:raycastBatchAsync(lidar):await()
    print(cast:hit(45).distance)
end)
```

#### world:predictPath(position, velocity, options)

Predicts the flight of a body thrown from `position` with the vector `velocity`. It returns two values: the list of points the body passes, as `Vec2` values, and the [hit](#hit-tables) of the first shape it would reach, or `nil`.

The path follows the solver of the world. It advances in the sub-steps of the world, with its gravity and its speed limit, and with the gravity scale and the linear damping of the options. So the aim of a slingshot matches the real throw of a body with the same settings. It keeps one point per step, starting at the launch position. Between the points it sweeps a circle of `radius`, or a ray when the radius is 0. The path ends at the hit. There, the last point is the center of the circle as it touches, or the point of the hit of the ray. The table `options` is optional, and an unknown key raises `Unknown option "<key>".`.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `steps` | integer | `120` | Steps to predict, two seconds at the default fixed rate. |
| `step` | number | `haylen.fixedStep()` | Length of one step in seconds. |
| `radius` | number | `0` | Radius of the swept circle, usually the radius of the thrown body. |
| `gravityScale` | number | `1` | Gravity scale of the thrown body. |
| `linearDamping` | number | `0` | Linear damping of the thrown body. |
| `mask` | integer or list | every category | The categories the path hits, as in a [query filter](#query-filters). |
| `sensors` | boolean | `false` | Whether the path hits sensors, as in a [query filter](#query-filters). |
| `ignore` | Body2D or list | none | Bodies the path passes through, such as the body that waits to be thrown, as in a [query filter](#query-filters). |

A step that is not positive, a step count outside 1 to 65536, or a negative radius or damping raise `A path prediction needs a positive step, from 1 to 65536 steps, and a radius and damping of zero or more.`. The points of the path raise the errors of the queries once they leave the hundred kilometers that a world holds. A swept circle that starts touching a shape hits it at once. So leave the thrown body out with `ignore` or the mask, as the example does, or predict before the body exists. A position, velocity, step or gravity scale that is not finite raises `A path prediction needs a position, a velocity, a step and a gravity scale of finite numbers.`.

```lua
local physics2d = require('haylen.physics2d')
local graphics2d = require('haylen.graphics2d')
local input = require('haylen.input')
local m = require('haylen.math')
local scene = require('haylen.scene')

local kGround, kStones = 1, 2
local world, ground, camera, launch

scene.push({
    enter = function(self)
        world = physics2d.world(scene.world(self))
        ground = world:addBody({type = 'static', position = {0, 300}, shape = physics2d.newBox({2000, 40}), category = kGround})
        camera = graphics2d.newCamera()
        launch = m.vec2(-400, 200)
        self.velocity = m.vec2(0, 0)
    end,
    update = function(self, dt)
        local x, y = camera:screenToWorld(input.mousePosition())
        self.velocity = (launch - m.vec2(x, y)) * 4
        if input.mousePressed() then
            local stone = world:addBody({position = {launch.x, launch.y}, linearVelocity = {self.velocity.x, self.velocity.y}, shape = physics2d.newCircle(8), category = kStones, mask = kGround})
        end
    end,
    fixedUpdate = function(self, step)
        world:step(step)
    end,
    render = function(self)
        graphics2d.beginWorld(camera)
        local points, hit = world:predictPath(launch, self.velocity, {radius = 8, mask = kGround})
        graphics2d.drawPolyline(points, 2, '#FFFFE080')
        if hit then
            graphics2d.drawCircle(hit.point.x, hit.point.y, 6, '#FFFF6040')
        end
        world:debugDraw()
    end,
})
```

#### physics2d.newRayBatch(count)

Creates a [`RayBatch2D`](#raybatch2d) of `count` rays, 0 by default. Each ray starts at the origin, points along x and has length zero, so it hits nothing until `batch:setRay` or `batch:writeRays` sets it. A batch holds up to 1048576 rays, and a larger count raises `A ray batch holds at most 1048576 rays.`.

```lua
local physics2d = require('haylen.physics2d')

local sensors = physics2d.newRayBatch(64)
print(sensors.size) -- 64
```

#### physics2d.drawRay(from, to, hit, order)

Draws one ray from the point `from` to the point `to` on the current canvas right away. When `hit` is a [hit table](#hit-tables), the ray stops at its `point`, with a dot on it and a short line along its `normal`. A `nil` or `false` hit draws the whole ray. The optional table `order` takes the `layer`, `depth` and `blend` fields of [`haylen.graphics2d`](graphics2d.md).

```lua
local physics2d = require('haylen.physics2d')
local graphics2d = require('haylen.graphics2d')
local m = require('haylen.math')
local scene = require('haylen.scene')

local world, shield, camera

scene.push({
    enter = function(self)
        world = physics2d.world(scene.world(self), {gravity = {0, 0}})
        shield = world:addBody({type = 'static', position = {300, 0}, shape = physics2d.newCircle(40)})
        camera = graphics2d.newCamera()
    end,
    render = function(self)
        graphics2d.beginWorld(camera)
        local ray = m.ray2dBetween({0, 0}, {600, 0})
        physics2d.drawRay(ray.origin, ray:endPoint(), world:raycast(ray), {layer = 100})
    end,
})
```

#### world:debugDrawRays(order)

Draws the casts that the world recorded since the last call while `world.debugRays` was `true`, and clears them. The ray casts, the shape casts, `world:bounceRay`, `world:rayFan` and `world:raycastBatch` record their casts. It draws each ray up to its hit or its end, with a dot on the hit and a short line along its normal. Shape casts draw the path of their position, and a ray without end draws nothing past its origin. Call it from the `render` callback of a scene after `graphics2d.beginWorld()`. The optional table `order` takes the `layer`, `depth` and `blend` fields of [`haylen.graphics2d`](graphics2d.md).

The world keeps the casts of one frame at most. The first cast of a new frame drops the casts that no call drew. So recording without drawing never piles up casts.

```lua
local physics2d = require('haylen.physics2d')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local world, wall, camera

scene.push({
    enter = function(self)
        world = physics2d.world(scene.world(self), {gravity = {0, 0}})
        wall = world:addBody({type = 'static', position = {200, 0}, shape = physics2d.newBox({20, 400})})
        world.debugRays = true
        camera = graphics2d.newCamera()
    end,
    update = function(self, dt)
        world:rayFan({0, 0}, 0, math.rad(90), 9, 400)
    end,
    render = function(self)
        graphics2d.beginWorld(camera)
        world:debugDrawRays({layer = 100})
    end,
})
```

### Contacts and events

#### world:on(event, listener, options)

Connects `listener` to an event of the world and returns a `Connection`. The table `options` takes `owner`, whose end disconnects the listener. Without one it belongs to the [default owner](events.md#owners), or without that to the world, so a listener that refers to the world never keeps it alive. The events are `contactBegin`, `contactPersist`, `contactEnd`, `hit`, `sensorBegin`, `sensorEnd`, `bodyWake`, `bodySleep` and `jointBreak`. Every listener runs inside `world:step()` for the events of that step, in this order: contact begins, contacts that continue, contact ends, hits, sensor begins, sensor ends, bodies that woke, bodies that fell asleep and joint breaks. The world gathers the events of a step before the first listener runs. So a listener may destroy bodies, or even step the world again, and every event of the step still arrives. A listener ends with its owner or with `disconnect` on its connection, and a name that is no event raises `The 2D physics world has no event "<name>".` with the names it has.

Every call and every event gives the same value for the same body while a script keeps it, so a table finds what it holds under a body, such as `enemies[hit.body]`, and a body that comes later never finds what belonged to one that went. The state of a body may also stay in `body.data`.

Bodies decide which events they raise with the switches of the [body options](#worldaddbodyoptions). A contact raises `contactBegin` and `contactEnd` when either of its bodies has `contactEvents` on, `contactPersist` when either has `persistEvents` on, and `hit` when either has `hitEvents` on. So quiet bodies, such as the debris of an explosion, turn them off on both sides. A sensor reports a visitor only when both bodies have `sensorEvents` on. A body raises `bodyWake` and `bodySleep` when it has `sleepEvents` on.

#### Contact tables

The contact tables of `contactBegin`, `contactPersist`, `contactEnd` and `hit`, and the tables of [`body:contacts()`](#bodycontacts), tell what the contact did in the last step, in world units. The [guide](../2d/physics.md#what-a-contact-tells) explains what each value is good for.

| Field | Type | Meaning |
| --- | --- | --- |
| `first`, `second` | `Body2D` or nil | The two bodies, each `nil` in the events of the world for a body that was destroyed. |
| `point` | `Vec2` or nil | The first contact point, or `nil` without points. |
| `normal` | `Vec2` | The contact normal as a unit vector, pointing from the first body toward the second. So the second body was hit from the side the normal points away from, and the first from the side it points to. |
| `speed` | number | How fast the bodies closed in along the normal before the step solved them, the fastest over the points, in world units per second. It is 0 for bodies that rest or move apart. |
| `points` | list | The one or two points of the contact. Each is a table with `point`, `separation`, `normalImpulse` and `tangentImpulse`. |
| `firstShape`, `secondShape` | integer or nil | The index of the child of the compound of each body that touches, counted from 1, or `nil` for a body whose shape is not a compound. |

The fields of each point mean this:

- The field `separation` is the distance between the surfaces there, negative while they overlap.
- The fields `normalImpulse` and `tangentImpulse` are the impulses that pushed the bodies apart and held them along the surface in the last sub-step, in kilograms times world units per second. The force that presses the bodies together is the sum of the normal impulses divided by the time of a sub-step, `dt / world.subSteps`.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
world:on('contactBegin', function(contact)
    -- Damage grows with the speed of the impact, and the normal tells which side took it.
    if contact.speed > 300 then
        print('Hard landing', contact.speed, contact.normal.y > 0 and 'on top' or 'from below', #contact.points)
    end
end)
```

#### contactBegin(contact)

Raised when solid parts of two bodies start touching. The table `contact` is a [contact table](#contact-tables) with the two bodies as `first` and `second`, where `firstShape` and `secondShape` name the children that touch and `speed` is how fast the bodies met.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
local ground = world:addBody({type = 'static', position = {0, 200}, shape = physics2d.newBox({800, 40})})
local player = world:addBody({position = {0, 0}, shape = physics2d.newBox({32, 48})})
player.data = {name = 'player', grounded = false}

world:on('contactBegin', function(contact)
    for _, body in ipairs({contact.first, contact.second}) do
        if body.data and body.data.name == 'player' then
            body.data.grounded = true
        end
    end
end)
```

#### contactPersist(contact)

Raised in every step after the one of `contactBegin` while solid parts of two bodies keep touching, when either body has `persistEvents` on. The table `contact` is the [contact table](#contact-tables) of the step, so it tells how hard the bodies press each other now. A body that sleeps raises none until it wakes.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
local plate = world:addBody({type = 'static', position = {0, 200}, shape = physics2d.newBox({120, 20}), persistEvents = true})

world:on('contactPersist', function(contact)
    if contact.first == plate or contact.second == plate then
        local impulse = 0
        for _, point in ipairs(contact.points) do
            impulse = impulse + point.normalImpulse
        end
        print('The plate carries', impulse)
    end
end)
```

#### contactEnd(contact)

Raised when solid parts of two bodies stop touching. The table `contact` carries `firstShape` and `secondShape`. It has no `point`, its normal and speed are 0, and its `points` list is empty. When a body was destroyed during the step, `first` or `second` is `nil`.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
world:on('contactEnd', function(contact)
    if contact.first and contact.second then
        print('Separated', contact.first.data, contact.second.data)
    end
end)
```

#### hit(contact)

Raised when solid parts of two bodies hit each other faster than `world.hitThreshold`. That is one meter per second, or `pixelsPerMeter` world units per second, unless the world sets it. The table `contact` is a [contact table](#contact-tables). So it holds the hit point, the normal and `speed`, the approach speed in world units per second, with the points of the contact. Use it for impact sounds and damage.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')
local assets = require('haylen.assets')
local audio = require('haylen.audio')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld, {hitThreshold = 120})
local thud = assets.load('sfx/thud.wav')

world:on('hit', function(contact)
    audio.play(thud, {volume = math.min(1, contact.speed / 800), x = contact.point.x, y = contact.point.y})
end)
```

#### sensorBegin(event)

Raised when a body starts to overlap a sensor, a sensor body or a sensor child of a compound. The table `event` holds `sensor`, the body of the sensor, `visitor`, the other body, and `sensorShape` and `visitorShape`, the indices of the children of the two compounds that met, counted from 1, each `nil` for a body whose shape is not a compound.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
local zone = world:addBody({type = 'static', position = {0, 200}, shape = physics2d.newBox({200, 40}), sensor = true})
zone.data = {kind = 'water'}

world:on('sensorBegin', function(event)
    if event.sensor.data and event.sensor.data.kind == 'water' then
        event.visitor.gravityScale = 0.3
    end
end)
```

#### sensorEnd(event)

Raised when a body stops overlapping a sensor, with the same table as `sensorBegin`. When a body was destroyed during the step, `sensor` or `visitor` is `nil`.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
world:on('sensorEnd', function(event)
    if event.visitor then
        event.visitor.gravityScale = 1
    end
end)
```

#### bodyWake(body)

Raised for every body with `sleepEvents` on that woke, in the step or since the step before, such as a body that the app woke or a body that was just made awake.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
world:on('bodyWake', function(body)
    body.data.settled = false
end)

local crate = world:addBody({position = {0, 0}, shape = physics2d.newBox({40, 40}), sleepEvents = true})
crate.data = {settled = false}
```

#### bodySleep(body)

Raised for every body with `sleepEvents` on that fell asleep, in the step or since the step before, such as debris that the app can draw into a still picture or take out of the world.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
world:on('bodySleep', function(body)
    body.data.settled = true
end)

local crate = world:addBody({position = {0, 0}, shape = physics2d.newBox({40, 40}), sleepEvents = true})
crate.data = {settled = false}
```

#### jointBreak(joint, info)

Raised for every joint that the step broke, because its force passed its `breakForce` or its torque passed its `breakTorque`. The handle `joint` already reports `valid == false`. The table `info` holds `first` and `second`, the bodies the joint held, each `nil` when it is gone and `second` `nil` for a joint to the world. It also holds `force` and `torque`, the size of the load that broke the joint, in world units.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
world:on('jointBreak', function(joint, info)
    print('A joint broke under', info.force, 'with', info.first and info.first.data)
end)
```

#### world:readContactBegins(list)

Fills the table `list` with one table for each contact that began in the last step and returns the count of contacts. It reads the `contactBegin` events without one call into Lua for each, so it suits a step with many events, such as a pile of thousands of bodies, as the [guide](../2d/physics.md#reading-events-in-one-call) explains. Each table holds these fields:

| Field | Type | Meaning |
| --- | --- | --- |
| `firstData`, `secondData` | any | The `data` of the two bodies, or `nil` for a body without data or one that is gone. |
| `x`, `y`, `normalX`, `normalY` and `speed` | number | The point, the normal and the speed of the [contact table](#contact-tables) as numbers, with `0, 0` for a contact without points. |

The list keeps its tables from one read to the next, and a read writes over them, so a step whose events fit the tables that the list already holds allocates nothing. Copy a value that must outlive the next read. The list may hold tables past the count from an earlier step, so a loop runs from 1 to the count. A `list` that is no table raises a bad argument error with `table expected`, and a destroyed world raises `The physics world was destroyed.`.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
local begins = {}

local function step(dt)
    world:step(dt)
    for index = 1, world:readContactBegins(begins) do
        local contact = begins[index]
        if contact.firstData == 'player' or contact.secondData == 'player' then
            print('The player touched something at', contact.x, contact.y)
        end
    end
end
```

#### world:readContactPersists(list)

Fills `list` with the contacts that continued in the last step, the `contactPersist` events, as `world:readContactBegins()` does, and returns their count.

#### world:readContactEnds(list)

Fills `list` with the contacts that ended in the last step, the `contactEnd` events, as `world:readContactBegins()` does, and returns their count. Their numbers are 0.

#### world:readHits(list)

Fills `list` with the hits of the last step, the `hit` events, as `world:readContactBegins()` does, and returns their count. The field `speed` of each one is how fast its bodies met.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
local hits = {}

local function step(dt)
    world:step(dt)
    local count = world:readHits(hits)
    print(count, 'hits in this step')
end
```

#### world:readSensorBegins(list)

Fills `list` with one table for each visitor that entered a sensor in the last step, the `sensorBegin` events, and returns their count. Each table holds `sensorData` and `visitorData`, the `data` of the body of the sensor and of the body that entered it, each `nil` for a body without data or one that is gone. The list keeps its tables as the list of `world:readContactBegins()` does.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
local entered = {}

local function step(dt)
    world:step(dt)
    for index = 1, world:readSensorBegins(entered) do
        print(entered[index].visitorData, 'entered', entered[index].sensorData)
    end
end
```

#### world:readSensorEnds(list)

Fills `list` with the visitors that left a sensor in the last step, the `sensorEnd` events, as `world:readSensorBegins()` does, and returns their count.

#### Contact rules

The property `world.contactRules` holds rules that the world applies to every contact, described as data, so a script sets them as well as C++. The world reads them on the threads of its steps, where no Lua runs, so they cost no call into Lua. The table has three lists, and each one may be left out:

- `ignore` holds pairs of categories whose bodies never touch, even where their filters let them collide. Each entry names its two sides in `first` and `second`, each a category name of `physics2d.categories` in `haylen.json`, a whole number of 32 bits or a list of both, as the option `category` of a body takes. A body matches a side when its category shares a bit with it.
- `ignoreGroups` holds pairs of groups whose bodies never touch. Each entry names two groups other than `0` in `first` and `second`.
- `materials` holds the friction and the restitution of the contacts between the categories of `first` and `second`, which replace what the bodies combine. A rule without `second` matches every body, and a later rule that matches the same contact wins for the values it gives. Each rule gives `friction`, `restitution` or both.

The rules match the categories and groups of the bodies, not those of the children of a compound. Writing the property replaces every rule from the next step on, and reading it returns a new table in the same form, where a material without `second` shows every category, `4294967295`. A table with a mistake raises an error and leaves the rules the world had. The rules decide before the contact listeners of C++, which never hear a pair that the rules keep apart.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local world = physics2d.world(nodes.newWorld())
local kPlayer = 1
local kGhost = 2
local kIce = 4

world.contactRules = {
    ignore = {{first = kPlayer, second = kGhost}},
    ignoreGroups = {{first = 1, second = 2}},
    materials = {{first = kPlayer, second = kIce, friction = 0.02}, {first = kIce, restitution = 0}},
}
print(#world.contactRules.materials) -- 2
```

### Explosions

#### world:explode(options)

Pushes the dynamic bodies around a point away from it. It returns a list of `{body, point, impulse}` tables, with the point each body was pushed at and the impulse it took, a `Vec2`. Each body takes the impulse, scaled by the falloff over its distance, at the point of its shapes closest to the center. So bodies hit off center spin. The table `options` is required, and an unknown key raises `Unknown option "<key>".`. A radius that is not positive and finite or an impulse that is not finite raises `An explosion needs a positive and finite radius and a finite impulse.`.

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `center` | Vec2 | `{0, 0}` | Center of the blast. |
| `radius` | number | `100` | Reach of the blast. |
| `impulse` | number | `500` | Impulse at the center. |
| `falloff` | string | `'linear'` | How the impulse fades toward the radius: `'none'`, `'linear'` or `'quadratic'`. |
| `occlusion` | boolean | `false` | Spares the bodies behind other shapes, as seen from the center. Sensors and shapes outside the mask never shield a body. |
| `mask` | integer or list | every category | The categories of the bodies the blast reaches and of the shapes that shield them, as in a [query filter](#query-filters). Another value raises `The option "mask" of an explosion takes the names of categories or whole numbers of 32 bits.`. |

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
local barrel = world:addBody({position = {40, 0}, shape = physics2d.newCircle(16)})
local hits = world:explode({center = {0, 10}, radius = 200, impulse = 800, occlusion = true})
for _, hit in ipairs(hits) do
    print(hit.body == barrel, hit.impulse.x, hit.impulse.y)
end
```

### Senses

The senses give the agents of a 2D world what they see and hear in world units, and publish it into the [perception](ai.md#perceptions) of each agent, whose records hold `Vec2` positions. A [sight](#sight2d) and a [hearing](#hearing2d) sit on the body of an agent and act after every step of the world, and the perception calls its listeners as `world:step` returns. Every sight of a step looks on the job system of the world, so no call of Lua runs for each agent. Teams are the categories of the shapes. The [AI guide](../core/ai.md#perception) explains how senses and decisions fit together.

#### world:reportNoise(position, options)

Reports a noise at `position`, which every hearing of the world hears in the next step when it lies within the range of the hearing and of the noise. A noise is as loud as its `loudness` at its position and fades to nothing at its `range`. The table `options` is optional, and an unknown key raises `Unknown option "<key>".`.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `range` | number | `300` | How far the noise carries, in world units. |
| `loudness` | number | `1` | How loud it is at its position, from 0 to 1. |
| `source` | Body2D | none | The body that made it, which its hearers perceive. A noise without a body is perceived with a `target` of `nil`. |
| `team` | integer | the category of the first part of the source | The categories of the noise, which the `mask` of a hearing reads. A noise without a source and a team reaches every hearing. |

A range of zero or less raises `The range of a noise must be a finite number of world units above zero.`, a loudness out of 0 to 1 raises `The loudness of a noise must be a number from 0 to 1.`, and a source of another world raises `The source of a noise must be a live body of the world of its senses.`.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld, {gravity = {0, 0}})
local thief = world:addBody({position = {40, 80}, shape = physics2d.newCircle(10), category = 2})
world:reportNoise(thief.position, {range = 160, loudness = 0.8, source = thief})
```

#### Senses2D

A `Senses2D`, named `haylen.Senses2D` in messages, holds the sights, hearings and noises of one 2D world, which the first sight, hearing or noise of the world makes. The world keeps it for itself, so an app never holds one. It has no methods or properties.

## BodyEvents2D

A `BodyEvents2D` hears the contacts and the sensors of the body that a `body2d` component built, seen from that body, so a node reacts to what it touches without looking for its body in every event of the world. The function [`physics2d.bodyEvents`](#physics2dbodyeventscomponent) returns it. It stays the same while the component lives, however often a change of its properties builds the body again.

```lua
local physics2d = require('haylen.physics2d')

local crate = node:addComponent('body2d', {shape = 'box'})
physics2d.bodyEvents(crate):on('contactBegin', function(event)
    print('Touched', event.node and event.node.name or 'the ground')
end, {owner = self})
```

### BodyEvents2D properties

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `component` | [Component](nodes.md#component) | read | The body component. |

### bodyEvents:on(event, listener, options)

Calls `listener` with one table for every event of the name `event`, and returns a [`Connection`](signal.md#connection). The table `options` takes `owner`, whose end disconnects the listener. An unknown name raises an error that ends with `(unknown value '<name>')`.

| Event | When it arrives | Switch of the component |
| --- | --- | --- |
| `contactBegin` | The body starts to touch another. | `contactEvents` |
| `contactEnd` | The body stops touching another. | `contactEvents` |
| `hit` | The body hits another faster than the hit speed of the world. | `hitEvents` |
| `sensorBegin` | The body enters a sensor, or a body enters it when it is a sensor. | `sensorEvents` |
| `sensorEnd` | The body leaves a sensor, or a body leaves it when it is a sensor. | `sensorEvents` |

The table holds `body`, the [`Body2D`](#body2d) of the component, `other`, the body it met, and `node`, the node whose component built the other body, or `nil` for a body that the app added itself. The events of contacts also hold the fields of the [contact tables](#contact-tables), whose `normal` points from `body` toward `other`. A sensor event holds `firstShape` and `secondShape` besides the bodies. A body that is gone, such as one that a listener destroyed, arrives as `nil`.

The listeners run inside `world:step()`, after the bodies moved, and may change nodes, components and bodies. The world gathers every event of a step before the first one runs, so an event of a body that a listener removed still arrives. The switches of either body raise a contact, as [contacts and events](#contacts-and-events) explains.

## BodyList2D

A `BodyList2D`, named `haylen.BodyList2D` in messages, is an ordered list of bodies of one world, which [`world:newBodyList`](#worldnewbodylistbodies) makes. The engine reads it in place, so `world:readTransforms` and `world:writeTransforms` walk no Lua table and a frame that hands thousands of bodies over runs no Lua for each one. A list reads like a Lua array, and `ipairs` walks it.

| Member | Meaning |
| --- | --- |
| `list[index]` | The body at the position, or `nil` past the ends. |
| `#list` | The number of bodies. |
| `list[index] = body` | Replaces the body at the position, or adds one at `#list + 1`. |
| `list:add(body)` | Adds the body after the last one. |
| `list:remove(index)` | Takes the body at the position out, or the last one without a position, moves the later ones down and returns it. |
| `list:clear()` | Takes every body out. |

- A body of another world raises `This 2D body belongs to another 2D physics world.`.
- A body that was destroyed raises `The 2D physics body was destroyed.` when it joins. A body that the list holds when it is destroyed stays in the list until the app takes it out, and the calls that read the list raise their error for it.
- A position outside `1` to `#list + 1` raises `The list holds <count> values, so a value goes at a position from 1 to <count + 1>.`, and `nil` raises `A list holds no nil. Take a value out with "remove".`.
- A position that `remove` does not hold raises `The list holds <count> values, so it has no position <index> to remove.`, and an empty list raises `The list is empty, so it has nothing to remove.`.

```lua
local crates = world:newBodyList()
for index = 1, 100 do
    crates:add(world:addBody({shape = box, position = {index * 20, 0}}))
end
crates:remove():destroy() -- Takes the last crate out and destroys it.
```

## CollisionShape2D

A `CollisionShape2D`, named `haylen.CollisionShape2D` in messages, is the outline a body collides with. The `new` functions of the module make one in world units, around the origin of the body that takes it. A shape never changes once it is made, so one shape serves any number of bodies in any number of worlds, such as every crate of a level. A body takes a shape with the `shape` option of [`world:addBody`](#worldaddbodyoptions) or with its `shape` property. The material, the collision filter, the sensor flag and the event switches belong to the body, not to the shape. So bodies that share one shape can still bounce, filter and sense in their own ways. Two values of the same shape compare equal with `==`.

### physics2d.newCircle(radius)

Makes a circle of `radius` around the origin. A radius that is not positive or not finite raises `A physics circle needs a positive, finite radius.`.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
local ball = world:addBody({position = {0, 0}, bullet = true, shape = physics2d.newCircle(8), restitution = 0.8, density = 0.5, rollingResistance = 0.05})
```

### physics2d.newBox(size)

Makes a box centered on the origin. The size is a `Vec2` or a table `{width, height}`. A width or height that is not positive or not finite raises `A physics box needs a positive, finite size.`.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
local crate = physics2d.newBox({32, 32})
for index = 1, 5 do
    world:addBody({position = {index * 40, 0}, shape = crate, friction = 0.4})
end
```

### physics2d.newCapsule(first, second, radius)

Makes a capsule: the segment from `first` to `second`, rounded by `radius`. The two points are the centers of the round ends, as `Vec2` values or `{x, y}` tables. Capsules suit characters, because they slide over the seams between tiles. A radius that is not positive or not finite raises `A physics capsule needs a positive, finite radius.`, and a center that is not finite raises `A physics capsule needs finite centers.`.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
local hero = world:addBody({position = {0, 0}, locks = {rotation = true}, shape = physics2d.newCapsule({0, -16}, {0, 16}, 12), friction = 0})
```

### physics2d.newSegment(first, second)

Makes a line segment from `first` to `second`. Segments have no area, so they suit static walls and floors. Two ends in the same place raise `A physics segment needs two different ends.`, and an end that is not finite raises `A physics segment needs finite ends.`. A body takes a segment only when its ends lie more than 0.005 meters apart in the world of the body, which is 0.32 world units at the default 64 pixels per meter. Closer ends raise `A physics segment needs ends more than 0.005 meters apart.` when the body takes the shape.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
local floor = world:addBody({type = 'static', shape = physics2d.newSegment({-400, 200}, {400, 200})})
```

### physics2d.newPolygon(points)

Makes a simple polygon through `points`, a list of `Vec2` values or `{x, y}` tables. The shape splits its outline into convex pieces of at most eight points, which its `pieces` property lists, so a concave outline collides with its real form.

These errors can happen:

- Fewer than three points raise `A physics polygon needs at least three points.`.
- A point that is not finite raises `A physics polygon needs finite points.`.
- An outline without area raises `A physics polygon needs an outline with an area.`.
- A body whose world finds every piece thinner than its collision margin raises `A physics polygon needs an outline wider than the collision margin of its world.` when it takes the shape.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
local ramp = world:addBody({type = 'static', position = {0, 100}, shape = physics2d.newPolygon({{0, 0}, {200, 0}, {200, -80}})})
local cave = world:addBody({type = 'static', position = {300, 100}, shape = physics2d.newPolygon({{0, 0}, {120, 0}, {60, -40}, {120, -120}, {0, -120}}), friction = 0.9})
print(#cave.shape.pieces)
```

### physics2d.newChain(points, options)

Makes a chain of one-sided segments through `points`. Chains suit terrain outlines: bodies slide over the joints between their segments without catching, as the [guide](../2d/physics.md#bodies-catch-on-the-joints-between-tiles) explains. The optional table `options` takes `loop` and `ghosts`, and an unknown key raises `Unknown option "<key>".`.

- With `loop` set to `true`, the chain closes its outline and needs at least four points.
- An open chain needs at least two points. It collides along every segment between the points it lists.
- The option `ghosts` of an open chain is a list of two points, the one before its first point and the one after its last, where a longer outline goes on in another chain. Bodies then slide over the joint of the two chains as they do inside one, so a long ground split into parts, which change one by one, has no seams. Without them the outline goes on straight. Another count of points raises `The "ghosts" of a physics chain are two points, the one before its first point and the one after its last.`, and ghosts with `loop` raise `Only an open physics chain takes ghosts, since a loop goes on with its own points.`.
- Fewer points raise `A physics chain needs at least four points for a loop and two for an open chain.`.
- In the world of a body, a point at most 0.005 meters from the one before it merges into it, and so does the last point of a loop that closes on the first, because Box2D needs every segment longer than that. That is 0.32 world units at the default 64 pixels per meter. Too few points left raise `A physics chain needs at least four points for a loop and two for an open chain, each more than 0.005 meters from the one before it.` when the body takes the shape.
- A chain takes the friction, restitution, rolling resistance, tangent speed, one-way side, filter and events of its body. It has no area, so it adds no mass.
- A chain is never a sensor. A sensor body that takes one, or a chain child marked as a sensor, raises `A physics chain cannot be a sensor.`.

Each segment collides only on its left side as seen on screen, walking from one point to the next. Bodies pass through it from the other side. So an open chain listed from left to right carries bodies on top of it. A loop listed counter-clockwise on screen holds bodies inside it, like the walls of an arena. A loop listed clockwise on screen is solid from the outside, like an island. Ray casts hit a chain only from its solid side too, while shape casts find it from both sides.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
local hills = world:addBody({type = 'static', shape = physics2d.newChain({{-600, 200}, {-300, 150}, {0, 220}, {300, 120}, {600, 200}}), friction = 0.8})

-- Down the left wall, along the floor and up the right wall, so the walls face inward.
local tank = world:addBody({type = 'static', shape = physics2d.newChain({{-300, -200}, {-300, 300}, {300, 300}, {300, -200}})})

local rock = world:addBody({type = 'static', shape = physics2d.newChain({{-60, -40}, {60, -40}, {60, 40}, {-60, 40}}, {loop = true})})
```

### physics2d.newCompound(children)

Makes a compound: one shape built from other shapes, each placed in the space of the compound, such as a cart with a box for its bed and two circles for its wheels. The argument `children` is a list of tables with these keys, and an unknown key raises `Unknown option "<key>".`.

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `shape` | CollisionShape2D | required | The shape of the child, of any kind but a compound. |
| `position` | Vec2 | `{0, 0}` | Where the child sits in the space of the compound. |
| `rotation` | number | `0` | How far the child turns around its position, in radians. |
| `sensor` | boolean | the body's | Makes the child a sensor, or a solid part with `false`, whatever the body says. |
| `density`, `friction`, `restitution`, `rollingResistance`, `tangentSpeed`, `oneWay` | number or Vec2 | the body's | The material of the child, with the keys of the [body options](#worldaddbodyoptions). |
| `category`, `mask`, `group` | integer | the body's | The collision filter of the child, as [collision filtering](#collision-filtering) describes. |

A child takes the material, the filter and the sensor flag of its body unless it gives its own. A child that sets any key of the material has a material of its own, and the keys it leaves out take their defaults, not the values of the body. The filter works the same way. So a cart can carry a sensor that finds its load, and a spiked ball can have a bouncy core with sharp, quiet spikes.

The children count from 1 in the order of the list. [Hits](#hit-tables), [contacts](#contact-tables) and [sensor events](#sensorbeginevent) name the child they met by that number, so code tells the wheel of a cart from its bed.

These errors can happen:

- A child without a shape raises a bad argument error with `haylen.CollisionShape2D expected`.
- A child that is a compound raises `A child of a physics compound cannot be a compound. List its children in the compound instead.`.
- A position or rotation that is not finite raises `A child of a physics compound needs a finite position.` or `A child of a physics compound needs a finite rotation.`.
- An invalid material raises the errors of the [body options](#worldaddbodyoptions).

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
local wheel = physics2d.newCircle(10)
local cart = physics2d.newCompound({
    {shape = physics2d.newBox({80, 20}), position = {0, -10}},
    {shape = wheel, position = {-30, 6}, friction = 0.9},
    {shape = wheel, position = {30, 6}, friction = 0.9},
    {shape = physics2d.newBox({70, 30}), position = {0, -35}, sensor = true},
})
local wagon = world:addBody({position = {0, 0}, shape = cart, density = 2})

world:on('sensorBegin', function(event)
    if event.sensor == wagon and event.sensorShape == 4 then
        print('A crate landed in the cart')
    end
end)
```

### CollisionShape2D properties

Every property is read-only, and each read returns new values. A property that the kind of the shape does not have raises the error in its row.

| Property | Type | Meaning |
| --- | --- | --- |
| `kind` | string | `'circle'`, `'box'`, `'capsule'`, `'segment'`, `'polygon'`, `'chain'` or `'compound'`. |
| `radius` | number | The radius of a circle or a capsule. Other kinds raise `Only circles and capsules have a radius.`. |
| `size` | Vec2 | The size of a box. Other kinds raise `Only boxes have a size.`. |
| `first`, `second` | Vec2 | The ends of a segment, or the centers of the round ends of a capsule. Other kinds raise `Only capsules and segments have ends.`. |
| `points` | list of Vec2 | The points of a polygon or a chain, as they were given. Other kinds raise `Only polygons and chains have points.`. |
| `loop` | boolean | Whether a chain closes into a loop. Other kinds raise `Only chains close into a loop.`. |
| `ghosts` | list or nil | The two points that the outline of an open chain goes on with, or nil for a chain without them and for every other kind. |
| `pieces` | list of lists of Vec2 | The convex pieces of a polygon, at most eight points each, and an empty list for the other kinds. |
| `children` | list of tables | The children of a compound, as the tables that `physics2d.newCompound` takes. A child that gives no material or filter of its own has none of those keys. Other kinds raise `Only compounds have children.`. |

```lua
local physics2d = require('haylen.physics2d')

local notch = physics2d.newPolygon({{0, 0}, {40, 0}, {40, 40}, {20, 10}, {0, 40}})
print(notch.kind, #notch.points, #notch.pieces)

local capsule = physics2d.newCapsule({0, -16}, {0, 16}, 12)
print(capsule.radius, capsule.first.y, capsule.second.y)

local rack = physics2d.newCompound({{shape = capsule, position = {20, 0}, friction = 0.2}})
local child = rack.children[1]
print(child.shape == capsule, child.position.x, child.friction)
```

## Body2D

A `Body2D`, named `haylen.Body2D` in messages, is an object that moves. The method `world:addBody()` makes one. A body collides through its [shape](#collisionshape2d), which the `shape` option or property gives it, and a body without a shape touches nothing. The material, the collision filter, the sensor flag and the event switches of the body apply to every part of its shape, unless a child of a compound gives its own, as [`physics2d.newCompound`](#physics2dnewcompoundchildren) describes.

Every member except `valid`, `world` and `destroy` raises `The body was destroyed.` once the body is gone. Two handles of the same body compare equal with `==`. The methods [`body:addSight`](#bodyaddsightoptions) and [`body:addHearing`](#bodyaddhearingoptions) give the body senses.

### world:addBody(options)

Adds a body to the world and returns it. The table `options` is optional, and an unknown key raises `Unknown option "<key>".`.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `type` | string | `'dynamic'` | The body type: `'static'`, `'kinematic'` or `'dynamic'`, as the [guide](../2d/physics.md#what-a-world-holds) explains. |
| `shape` | CollisionShape2D | `nil` | The [shape](#collisionshape2d) the body collides with. |
| `position` | Vec2 | `{0, 0}` | Position of the body origin. |
| `rotation` | number | `0` | Angle in radians. |
| `linearVelocity` | Vec2 | `{0, 0}` | Starting linear velocity in units per second. |
| `angularVelocity` | number | `0` | Starting spin in radians per second. |
| `linearDamping` | number | `0` | Slows the linear velocity over time. |
| `angularDamping` | number | `0` | Slows the spin over time. |
| `gravityScale` | number | `1` | Multiplies the world gravity for this body. |
| `locks` | table | nothing locked | The motion locks `{x, y, rotation}`, booleans that keep the body from moving along the x or the y axis of the world or from rotating, as the [guide](../2d/physics.md#bodies-held-on-one-line) explains. A lock left out is off. |
| `bullet` | boolean | `false` | Sweeps the body against dynamic and kinematic bodies too, not only static ones, so a fast projectile never passes a thin moving body. |
| `continuousThreshold` | number | `0.5` | How far the body may move in one step before continuous collision sweeps it, as a share of the distance at which it could pass through a surface. A lower value also sweeps slower bodies, as the [guide](../2d/physics.md#fast-bodies-pass-through-walls) explains. |
| `fastRotation` | boolean | `false` | Lifts the limit of 45 degrees of rotation per step, so wheels and rotors spin as fast as they are driven. Only creation sets it. |
| `sleepEnabled` | boolean | `true` | Lets the body fall asleep when it comes to rest. |
| `sleepVelocity` | number | `0.05 * pixelsPerMeter` | Speed in units per second below which the body may fall asleep, 3.2 at the default scale. |
| `density` | number | `1` | Mass per square meter, finite and not negative. The mass of the body comes from the density and the area of its shape. |
| `friction` | number | `0.6` | Friction coefficient, usually between 0 and 1, finite and not negative. |
| `restitution` | number | `0` | Bounciness, finite and not negative. At 1 a bounce keeps all the speed. |
| `rollingResistance` | number | `0` | Slows round parts that roll on others, such as a ball on grass, finite and not negative. |
| `tangentSpeed` | number | `0` | Turns the surface into a [conveyor](#conveyors) that carries touching bodies at this speed. |
| `oneWay` | Vec2 | `nil` | Makes the body a [one-way platform](#one-way-platforms). |
| `sensor` | boolean | `false` | Makes the body a sensor, which reports the bodies that overlap it and never collides. |
| `category` | integer or list | `1` | Collision category bits of the body, as [collision filtering](#collision-filtering) describes. |
| `mask` | integer or list | `0xFFFFFFFF`, every category | Categories the body collides with. |
| `group` | integer | `0` | Collision group, as [collision filtering](#collision-filtering) describes. |
| `contactEvents` | boolean | `true` | Lets the contacts of the body raise `contactBegin` and `contactEnd`. |
| `persistEvents` | boolean | `false` | Lets the contacts of the body raise `contactPersist` in every step that they continue. |
| `hitEvents` | boolean | `true` | Lets the contacts of the body raise `hit`. |
| `sensorEvents` | boolean | `true` | For a sensor, whether it detects visitors. For any other body, whether sensors detect it. |
| `sleepEvents` | boolean | `false` | Lets the body raise `bodyWake` and `bodySleep`. |

These errors can happen:

- A position, rotation, velocity or gravity scale that is not finite raises `The <value> of a 2D body must be a finite number.` or, for a position or a linear velocity, `The <value> of a 2D body must be a vector of two finite numbers.`.
- A damping that is negative or not finite raises `A physics body needs a finite damping of zero or more.`.
- A sleep threshold that is negative or not finite raises `A physics speed needs to be finite and zero or more.`.
- A continuous threshold that is negative or not finite raises `A physics body needs a finite continuous threshold of zero or more.`.
- A density, friction, restitution or rolling resistance that is negative or not finite raises `A physics material needs a finite density, friction, restitution and rolling resistance of zero or more.`.
- A tangent speed that is not finite raises `A physics material needs a finite tangent speed.`.
- A `oneWay` direction that is zero or not finite raises `A one-way direction needs a finite direction that is not zero.`.
- A sensor with a chain shape raises `A physics chain cannot be a sensor.`.
- A shape that the world cannot build at its scale raises the error of [its kind](#collisionshape2d), such as a segment shorter than the collision margin.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
local floor = world:addBody({type = 'static', position = {0, 300}, shape = physics2d.newBox({800, 40}), friction = 0.8})
local platform = world:addBody({type = 'kinematic', position = {0, 100}, linearVelocity = {60, 0}, shape = physics2d.newBox({160, 16})})
local arrow = world:addBody({position = {-300, 0}, linearVelocity = {900, 0}, rotation = 0.1, bullet = true, gravityScale = 0.5, shape = physics2d.newBox({24, 4})})
local player = world:addBody({position = {0, 0}, locks = {rotation = true}, linearDamping = 0.2, sleepEnabled = false, shape = physics2d.newCapsule({0, -16}, {0, 16}, 12)})
local wheel = world:addBody({position = {200, 0}, fastRotation = true, sleepVelocity = 1, shape = physics2d.newCircle(20), density = 2})
local coin = world:addBody({type = 'static', position = {100, 250}, shape = physics2d.newCircle(8), sensor = true})
```

### body:addChild(shape, options)

Adds a child to the compound of the body and returns its index, counted from 1. A body without a shape takes a compound of its own, with this child as its first. The body takes a new compound value with the child added, so a compound that other bodies share stays as it is. The mass of the body follows the new child at once, and the contacts of the other children go on.

The optional table `options` takes the keys of a child of [`physics2d.newCompound`](#physics2dnewcompoundchildren) except `shape`: `position`, `rotation`, `sensor` and the keys of a material and a filter of its own. An unknown key raises `Unknown option "<key>".`.

These errors can happen:

- A body whose shape is not a compound raises `Only a body whose shape is a compound, or that has no shape, takes children.`.
- A child that is a compound raises `A child of a physics compound cannot be a compound. List its children in the compound instead.`.
- A child that the world cannot build raises the error of its kind, and the body keeps its other children.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
local ship = world:addBody({position = {0, 0}, gravityScale = 0})
local hull = ship:addChild(physics2d.newBox({60, 20}))
local turret = ship:addChild(physics2d.newCircle(8), {position = {0, -14}, density = 0.2})
local radar = ship:addChild(physics2d.newCircle(200), {sensor = true})
print(hull, turret, radar, ship.childCount)
```

### body:removeChild(index)

Removes the child at `index` from the compound of the body. The children after it move down by one, so their indices in hits, contacts and sensor events move down too. The mass of the body follows at once. A body whose shape is not a compound raises `Only a body whose shape is a compound, or that has no shape, takes children.`, and an index outside the children raises `The 2D body has no child <index>, since its children go from 1 to <count>.`.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
local tower = world:addBody({type = 'static'})
for floor = 1, 5 do
    tower:addChild(physics2d.newBox({40, 20}), {position = {0, -floor * 20}})
end

-- Knocks off the top floor.
tower:removeChild(tower.childCount)
```

### body:changeChildren(removed, added)

Takes the children at the indices of the list `removed` out of the compound of the body and adds the children of the list `added` after those that stay, each a table of [`physics2d.newCompound`](#physics2dnewcompoundchildren), and returns the index of the first new one. It costs one walk of the compound however many change, so a wall that loses a hundred bricks at once changes in one call, where a hundred calls of [`body:removeChild`](#bodyremovechildindex) would walk it a hundred times. The errors of `body:addChild` and `body:removeChild` hold here too, an index that comes twice raises `The children to take out of a physics body are indices of its children, each once.`, and a failure leaves the body with the children it had.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
local wall = world:addBody({type = 'static'})
local brick = physics2d.newBox({40, 20})
local bricks = {}
for index = 1, 30 do
    bricks[index] = {shape = brick, position = {index * 40, 0}}
end
wall:changeChildren({}, bricks)

-- A blast takes three bricks and leaves a stone.
wall:changeChildren({4, 5, 6}, {{shape = physics2d.newCircle(8), position = {200, 0}}})
```

### body:overlaps()

Returns the list of bodies inside the sensor parts of the body after the last step, each once. It stays right through teleports and destroyed visitors, where counting the sensor events would not. Visitors need `sensorEvents` on, as for the events. Static bodies count too, so a pressure plate keeps a small gap above the ground it rests on, or the ground turns off its `sensorEvents`. A body without sensor parts returns an empty list.

```lua
local physics2d = require('haylen.physics2d')
local scene = require('haylen.scene')

local world, zone, crate

scene.push({
    enter = function(self)
        world = physics2d.world(scene.world(self))
        zone = world:addBody({type = 'static', position = {0, 200}, shape = physics2d.newBox({300, 60}), sensor = true})
        crate = world:addBody({position = {0, 0}, shape = physics2d.newBox({32, 32})})
    end,
    fixedUpdate = function(self, step)
        world:step(step)
        local inside = zone:overlaps()
        if #inside > 0 then
            print('The zone holds', #inside, 'bodies')
        end
    end,
})
```

### body:outlines()

Returns the outline of every part of the shape of the body, in world units, where the body is now. Each outline is a table with `points`, a list of `Vec2` values, and `closed`, which is `true` when the last point joins back to the first.

- A polygon or a box gives its corners, closed, one outline for each convex piece.
- A circle gives points around it, closed.
- A capsule gives points around its two round ends, closed, which join into its straight sides.
- A segment gives its two ends, open.
- A chain gives one outline through every point of the chain, closed for a loop. Open chains that go on where another one ends, such as those of a long ground of tiles, make one outline together.

Round outlines take one step every two world units of radius, between 16 and 96 steps for a whole turn. The call `graphics2d.drawPolygon(outline.points, color)` fills a closed outline, and `graphics2d.drawPolyline(outline.points, thickness, color, outline.closed)` strokes any of them. Use it to draw bodies that the engine made, such as the pieces of `physics2d.fracture` or the parts of `world:addRagdoll`, without knowing their shapes.

```lua
local physics2d = require('haylen.physics2d')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local world, camera, glass, pieces

scene.push({
    enter = function(self)
        world = physics2d.world(scene.world(self))
        camera = graphics2d.newCamera()
        glass = world:addBody({position = {0, -200}, shape = physics2d.newBox({64, 64})})
        pieces = physics2d.fracture(glass)
    end,
    fixedUpdate = function(self, step)
        world:step(step)
    end,
    render = function(self)
        graphics2d.beginWorld(camera)
        for _, piece in ipairs(pieces) do
            for _, outline in ipairs(piece:outlines()) do
                if outline.closed then
                    graphics2d.drawPolygon(outline.points, '#FF9AD0EC')
                end
                graphics2d.drawPolyline(outline.points, 2, '#FF1B1E2B', outline.closed)
            end
        end
    end,
})
```

### body:occluders()

Returns a list of [`Occluder2D`](lighting2d.md#occluder2d) values of [`haylen.lighting2d`](lighting2d.md), one for each part of the shape of the body, which block the lights with shadows. The occluders sit in the space of the body at its current position and rotation. Polygons, boxes, circles and capsules make closed occluders, and segments open ones. The segments of a chain join into one outline, closed when the chain loops. To follow a moving body, give its occluders its position and rotation in every frame.

```lua
local graphics2d = require('haylen.graphics2d')
local lighting2d = require('haylen.lighting2d')
local physics2d = require('haylen.physics2d')
local scene = require('haylen.scene')

local world, crate, floor, shapes, camera, lamp

scene.push({
    enter = function(self)
        world = physics2d.world(scene.world(self))
        crate = world:addBody({position = {0, -200}, shape = physics2d.newBox({40, 40})})
        floor = world:addBody({type = 'static', position = {0, 150}, shape = physics2d.newBox({600, 20})})
        shapes = crate:occluders()
        camera = graphics2d.newCamera()
        lamp = lighting2d.newLight({x = -250, y = 0, radius = 600, castsShadows = true, shadowFilter = 'pcf5'})
    end,
    update = function(self, dt)
        world:step(dt)
        for _, shape in ipairs(shapes) do
            shape.x, shape.y, shape.rotation = crate.x, crate.y, crate.rotation
        end
    end,
    render = function(self)
        graphics2d.beginWorld(camera, {ambientLight = '#FF181820'})
        graphics2d.drawRect({-600, -400, 1200, 800}, '#FF6A6A62')
        for _, shape in ipairs(shapes) do
            graphics2d.drawOccluder(shape)
        end
        graphics2d.drawLight(lamp)
    end,
})
```

### body:contacts()

Returns a list of the contacts of the body that touch, one table for each pair of touching parts. Each table is a [contact table](#contact-tables) read from this body, with `first`, this body, and `second`, the body it touches: `firstShape` is the child of this body that touches, `secondShape` the child it touches, each `nil` for a shape that is not a compound, and the normal points from this body toward `second`. Unlike the events, the list tells at any moment what a body stands on and pushes against, and how hard.

```lua
local physics2d = require('haylen.physics2d')
local input = require('haylen.input')
local scene = require('haylen.scene')

local world, ground, player, standing

scene.push({
    enter = function(self)
        world = physics2d.world(scene.world(self))
        ground = world:addBody({type = 'static', position = {0, 200}, shape = physics2d.newBox({800, 40})})
        player = world:addBody({position = {0, 0}, locks = {rotation = true}, shape = physics2d.newCapsule({0, -16}, {0, 16}, 12)})

        -- The ground lies below the player, so its normal points down, toward positive y.
        standing = function(body)
            for _, contact in ipairs(body:contacts()) do
                if contact.normal.y > 0.7 then
                    return true
                end
            end
            return false
        end
    end,
    update = function(self, dt)
        if input.keyPressed('space') and standing(player) then
            player:applyImpulse({0, -player.mass * 500})
        end
    end,
    fixedUpdate = function(self, step)
        world:step(step)
    end,
})
```

### body:applyForce(force, point, options)

Applies the force `force`, a `Vec2`, until the next step. Without `point`, the force acts on the center of mass. With a world point `point`, it also makes the body spin.

The force wakes the body and starts its sleep timer again, unless the table `options` gives `wake = false`. A force that does not wake acts only while the body is awake and leaves its sleep timer running, so a body that a steady push holds at rest still falls asleep, as the bodies in a [force field](#forcefield2d) do. Pass `nil` for `point` to push at the center of mass with options, such as `body:applyForce({0, -40}, nil, {wake = false})`. An unknown option raises `Unknown option "<key>".`. A force or a point that is not finite raises `The force of a 2D body must be a vector of two finite numbers.` or the same sentence with `point`, and so do the impulses and torques of the methods below with their names.

```lua
local physics2d = require('haylen.physics2d')
local input = require('haylen.input')
local scene = require('haylen.scene')

local world, ship

scene.push({
    enter = function(self)
        world = physics2d.world(scene.world(self))
        ship = world:addBody({gravityScale = 0, shape = physics2d.newBox({30, 20})})
    end,
    fixedUpdate = function(self, step)
        if input.keyDown('up') then
            ship:applyForce({0, -ship.mass * 600})
        end
        if input.keyDown('right') then
            ship:applyForce({0, -ship.mass * 50}, {ship.x + 15, ship.y})
        end
        world:step(step)
    end,
})
```

### body:applyImpulse(impulse, point)

Changes the velocity at once, by the impulse `impulse`, a `Vec2`, divided by the mass, and wakes the body. Without `point`, the impulse acts on the center of mass. With a world point `point`, it also makes the body spin.

```lua
local physics2d = require('haylen.physics2d')
local input = require('haylen.input')
local scene = require('haylen.scene')

local world, player

scene.push({
    enter = function(self)
        world = physics2d.world(scene.world(self))
        player = world:addBody({locks = {rotation = true}, shape = physics2d.newBox({32, 48})})
    end,
    update = function(self, dt)
        if input.keyPressed('space') then
            player:applyImpulse({0, -player.mass * 500})
        end
    end,
    fixedUpdate = function(self, step)
        world:step(step)
    end,
})
```

### body:applyTorque(torque, options)

Applies a torque until the next step. The torque is in kilograms times squared world units per second squared. The table `options` takes `wake`, as [`body:applyForce`](#bodyapplyforceforce-point-options) does.

```lua
local physics2d = require('haylen.physics2d')
local input = require('haylen.input')
local scene = require('haylen.scene')

local world, wheel

scene.push({
    enter = function(self)
        world = physics2d.world(scene.world(self), {gravity = {0, 0}})
        wheel = world:addBody({shape = physics2d.newCircle(32)})
    end,
    fixedUpdate = function(self, step)
        if input.keyDown('right') then
            -- Speeds the spin up by 3 radians per second every second.
            wheel:applyTorque(wheel.inertia * 3)
        end
        world:step(step)
    end,
})
```

### body:applyAngularImpulse(impulse)

Changes the angular velocity at once, by the impulse divided by the rotational inertia, and wakes the body. The impulse is in kilograms times squared world units per second.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld, {gravity = {0, 0}})
local coin = world:addBody({shape = physics2d.newCircle(8)})
-- Spins the coin up to 10 radians per second at once.
coin:applyAngularImpulse(coin.inertia * 10)
print(coin.angularVelocity)
```

### body:setTransform(position, rotation)

Teleports the body to `position`, and to the rotation in radians when the call names one, so a call without a rotation keeps the current angle. A teleport skips the sweeps of continuous collision and shoves aside what the body lands in. So it suits spawning and respawning. Bodies that push and carry others, such as moving platforms, move with [`body:moveTo()`](#bodymovetoposition-rotation-seconds) instead.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
local player = world:addBody({position = {0, 0}, shape = physics2d.newBox({32, 48})})
player:setTransform({100, -50})
```

### body:moveTo(position, rotation, seconds)

Gives the body the velocity that brings it to `position` and the angle `rotation` after `seconds`. So a kinematic platform that follows a path, a tween or an animation pushes and carries what touches it, instead of teleporting through it. The rotation defaults to the current one. The time defaults to one fixed step, `haylen.fixedStep()`, so one call per fixed step before `world:step()` moves the body exactly to each target. The velocity stays until something changes it, and a target the body already holds stops it. Static bodies ignore the call. A time that is not positive raises `A physics body moves to a target over a positive time.`.

```lua
local physics2d = require('haylen.physics2d')
local haylen = require('haylen')
local scene = require('haylen.scene')

local world, platform, crate

scene.push({
    enter = function(self)
        world = physics2d.world(scene.world(self))
        platform = world:addBody({type = 'kinematic', position = {0, 200}, shape = physics2d.newBox({160, 16})})
        crate = world:addBody({position = {0, 170}, shape = physics2d.newBox({32, 32})})
    end,
    fixedUpdate = function(self, step)
        local time = haylen.elapsed() + step
        platform:moveTo({math.sin(time) * 300, 200 + math.cos(time * 2) * 40})
        world:step(step)
    end,
})
```

### body:velocityAt(point)

Returns the velocity of the world point `point` as if it were fixed to the body, as a `Vec2`. It includes the spin of the body, so it gives the speed of the rim of a wheel, or of the ground under the feet of a character.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld, {gravity = {0, 0}})
local wheel = world:addBody({position = {0, 0}, linearVelocity = {10, 0}, angularVelocity = 2, shape = physics2d.newCircle(50)})
local rim = wheel:velocityAt({0, 50})
print(rim.x, rim.y) -- -90.0 0.0
```

### body:resetMass()

Computes the mass, the center of mass and the rotational inertia of the body again, from the density and the area of its shape. This undoes the values that the properties `mass`, `centerOfMass` and `inertia` set. Setting the shape, adding or removing a child and changing a density also compute them from the shape again.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
local barrel = world:addBody({shape = physics2d.newCircle(20)})
barrel.mass = barrel.mass * 3
barrel:resetMass()
print(barrel.mass)
```

### body:dropThrough(seconds)

Lets the body pass through every [one-way platform](#one-way-platforms) for `seconds`, 0.2 by default. After that, it still passes the platform it is inside until it leaves it. So a character drops through the platform it stands on and lands on the next one below. The call wakes the body. A negative or infinite time raises `A physics body drops through one-way platforms for a finite time of zero or more.`.

```lua
local physics2d = require('haylen.physics2d')
local input = require('haylen.input')
local scene = require('haylen.scene')

local world, ledge, player

scene.push({
    enter = function(self)
        world = physics2d.world(scene.world(self))
        ledge = world:addBody({type = 'static', position = {0, 100}, shape = physics2d.newBox({240, 8}), oneWay = {0, -1}})
        player = world:addBody({position = {0, 60}, locks = {rotation = true}, shape = physics2d.newCapsule({0, -12}, {0, 12}, 10)})
    end,
    update = function(self, dt)
        if input.keyPressed('down') then
            player:dropThrough(0.3)
        end
    end,
    fixedUpdate = function(self, step)
        world:step(step)
    end,
})
```

### body:renderTransform()

Returns the position, a `Vec2`, and the rotation at which to draw the body in this frame. In a world created with `interpolate`, the body lies between its transforms of the last two steps, blended by [`haylen.interpolation()`](haylen.md#hayleninterpolation). This keeps motion smooth when frames and fixed steps do not line up. A body that the last step did not move, or that a teleport placed, reads where it is. So does every body of a world without interpolation.

```lua
local physics2d = require('haylen.physics2d')
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local world, ground, crate, camera

scene.push({
    enter = function(self)
        world = physics2d.world(scene.world(self), {interpolate = true})
        ground = world:addBody({type = 'static', position = {0, 300}, shape = physics2d.newBox({1200, 40})})
        crate = world:addBody({position = {0, -200}, angularVelocity = 2, shape = physics2d.newBox({48, 48})})
        camera = graphics2d.newCamera()
    end,
    fixedUpdate = function(self, step)
        world:step(step)
    end,
    render = function(self)
        local position, rotation = crate:renderTransform()
        graphics2d.beginWorld(camera)
        graphics2d.draw(graphics.whiteTexture(), position.x, position.y, {width = 48, height = 48, rotation = rotation, color = '#FFC08040'})
    end,
})
```

### body:destroy()

Destroys the body with its joints, and releases its `data` at once. The senses of the body end with it, and so does the vehicle or the character that it is the body of. Destroying a body twice does nothing.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
local enemy = world:addBody({shape = physics2d.newCircle(10)})
enemy:destroy()
print(enemy.valid)
```

### body:moveToWorld(world)

Moves the body to another `PhysicsWorld2D` and returns the body there. From the next step, the body obeys that world, such as an object thrown through a portal into a world of other gravity.

The body keeps its type, place, rotation, velocities, damping, gravity scale, flags and mass. It keeps its shape, material, filter, sensor flag and events, with the settings of every child. All of these are in world units, so in a world of another `pixelsPerMeter` the body keeps its size and speed. Its `data` goes along. The body of the first world is destroyed with its joints, since joints cannot cross worlds, so the old handle reports `valid` as `false`, and the senses and the helper that depend on it end. Moving a body to the world it is in raises `A body moves only to another world.`.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')
local scene = require('haylen.scene')

scene.push({
    load = function(self)
        local land = physics2d.world(scene.world(self), {gravity = {0, 980}})
        local space = physics2d.world(nodes.newWorld({owner = self}), {gravity = {0, 0}})
        local rock = land:addBody({position = {0, 0}, linearVelocity = {400, 0}, shape = physics2d.newCircle(16), restitution = 0.4})
        rock.data = {name = 'rock'}

        rock = rock:moveToWorld(space) -- It floats on from here, with the speed it had.
        print(rock.world == space, rock.data.name)
    end,
})
```

### Body2D properties

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `valid` | boolean | read | The value is `false` once the body is destroyed. |
| `world` | World2D | read | The world that owns the body. |
| `type` | string | read and write | `'static'`, `'kinematic'` or `'dynamic'`. |
| `x`, `y` | number | read and write | Position of the body origin. Writing teleports the body. |
| `position` | Vec2 | read and write | Position as a `Vec2`. Writing takes a `Vec2` or `{x, y}` and teleports the body. |
| `rotation` | number | read and write | Angle in radians. |
| `linearVelocity` | Vec2 | read and write | Linear velocity in units per second. Writing takes a `Vec2` or `{x, y}`. |
| `angularVelocity` | number | read and write | Spin in radians per second. |
| `shape` | CollisionShape2D or nil | read and write | The [shape](#collisionshape2d) the body collides with. Writing a shape builds the parts again and gives the body the mass of their density and area, and the body keeps its material, filter, sensor flag and events. Writing `nil` leaves the body without collision. |
| `childCount` | integer | read | The number of children of the compound of the body, and 0 for a body without a shape. Another kind of shape raises `Only a body whose shape is a compound, or that has no shape, takes children.`. |
| `mass` | number | read and write | Mass in kilograms, computed from the shape. Writing it scales the inertia with it. |
| `inertia` | number | read and write | Rotational inertia around the center of mass, in kilograms times squared units. |
| `centerOfMass` | Vec2 | read and write | Center of mass in the space of the body. Writing takes a `Vec2` or `{x, y}`. A center low in the body keeps it upright, like a keel. |
| `worldCenter` | Vec2 | read | Center of mass in world units. |
| `awake` | boolean | read and write | Whether the body is awake. The solver skips sleeping bodies until something touches them. Writing `true` wakes the body. |
| `sleepEnabled` | boolean | read and write | Lets the body fall asleep when it comes to rest. |
| `sleepVelocity` | number | read and write | Speed in units per second below which the body may fall asleep. |
| `enabled` | boolean | read and write | A disabled body leaves the simulation and stops colliding until it is enabled again. It keeps its velocity for that moment. |
| `linearDamping` | number | read and write | Slows the linear velocity over time. It must be finite and not negative. |
| `angularDamping` | number | read and write | Slows the spin over time. It must be finite and not negative. |
| `gravityScale` | number | read and write | Multiplies the world gravity for this body. |
| `locks` | table | read and write | The motion locks `{x, y, rotation}`, as the option `locks` of `world:addBody` describes. Writing takes a new table, and a lock it leaves out turns off. |
| `bullet` | boolean | read and write | Sweeps the body against dynamic and kinematic bodies too. |
| `droppingThrough` | boolean | read | Whether the body passes through one-way platforms now for the time that `body:dropThrough` gave it. |
| `continuousThreshold` | number | read and write | How far the body may move in one step before continuous collision sweeps it, as a share of the distance at which it could pass through a surface. |
| `density`, `friction`, `restitution`, `rollingResistance`, `tangentSpeed` | number | read and write | The material of the body, as the options of [`world:addBody`](#worldaddbodyoptions) describe. Writing the density updates the mass. |
| `oneWay` | Vec2 or nil | read and write | Direction of a [one-way platform](#one-way-platforms) in the space of the body, or `nil` for a solid body. |
| `category`, `mask`, `group` | integer | read and write | The collision filter, as [collision filtering](#collision-filtering) describes. The default mask of every category reads as `4294967295`, which is `0xFFFFFFFF`. |
| `sensor` | boolean | read and write | Whether the body is a sensor. |
| `contactEvents`, `persistEvents`, `hitEvents`, `sensorEvents`, `sleepEvents` | boolean | read and write | The event switches of the body, as the options of `world:addBody` describe. |
| `bounds` | Rect2D | read | The box that holds every part of the body in world units, with the small collision margin of the world. |
| `data` | any | read and write | Any Lua value attached to the body, such as the entity it belongs to. |

The world keeps `data` until the body is destroyed. The method `body:destroy()` releases it at once and ends the senses and the helpers of the body. The next `world:step()` does both for the bodies destroyed any other way:

- The function `physics2d.fracture` destroyed them.
- The `destroy` of a rope, ragdoll, vehicle or character destroyed them.
- A terrain destroyed them.

These errors can happen:

- A mass, inertia or center of mass that is negative or not finite raises `A physics body needs a finite mass, center of mass and inertia of zero or more.`.
- A position, rotation, velocity or gravity scale that is not finite raises `The <value> of a 2D body must be a finite number.` or, for a position or a linear velocity, `The <value> of a 2D body must be a vector of two finite numbers.`.
- A damping that is negative or not finite raises `A physics body needs a finite damping of zero or more.`.
- A sleep threshold that is negative or not finite raises `A physics speed needs to be finite and zero or more.`. A continuous threshold that is negative or not finite raises `A physics body needs a finite continuous threshold of zero or more.`.
- A material, a one-way direction or a sensor flag that the options of `world:addBody` refuse raises the same error.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
local crate = world:addBody({position = {0, 0}, shape = physics2d.newBox({32, 32})})
crate.data = {name = 'crate', health = 3}
crate.linearVelocity = {120, 0}
crate.centerOfMass = {0, 12}
crate.sleepVelocity = 1
crate.type = 'kinematic'
crate.x = 50
print(crate.position.x, crate.linearVelocity.x, crate.mass, crate.inertia, crate.worldCenter.y, crate.awake, crate.world == world)
```

### Collision filtering

Two bodies collide when the category of each one shares a bit with the mask of the other. Categories and masks are whole numbers of 32 bits, from `0` to `0xFFFFFFFF`, so up to 32 categories exist, one for each bit. The options `category` and `mask` also take the name of a category of `physics2d.categories` in `haylen.json`, whose bit [`physics2d.category`](#physics2dcategoryname) returns, and a list of names and numbers, which they join into one value, so `{'enemy', 'pickup'}` is the bits of both. A negative number or one past 32 bits raises `The option "mask" of a 2D physics filter takes the names of categories or whole numbers of 32 bits.`, with the name of the option. So write the mask of every category but one as `0xFFFFFFFF & ~kFence`, since `~kFence` alone is negative in Lua. The group overrides both. Bodies that share a positive `group` always collide. Bodies that share a negative `group` never collide. The keys `category`, `mask` and `group` of [`world:addBody`](#worldaddbodyoptions) and the properties of the same names set the filter of a body, and a child of a compound that gives any of them has a filter of its own, so one part of a body can pass where the rest collides. The parts of a ragdoll or a vehicle share a negative group. So two figures with the same group pass through each other, and each figure that should hit the others takes a group of its own.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local kPlayer = 1
local kEnemy = 2
local kPickup = 4
local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)

local player = world:addBody({shape = physics2d.newBox({32, 48}), category = kPlayer, mask = kEnemy | kPickup})
local coin = world:addBody({type = 'static', position = {100, 0}, shape = physics2d.newCircle(8), category = kPickup, mask = kPlayer, sensor = true})

-- Parts of one ragdoll share a negative group and never collide with each other.
local torso = world:addBody({position = {300, 0}, shape = physics2d.newBox({20, 40}), group = -1})
local arm = world:addBody({position = {320, 0}, shape = physics2d.newBox({8, 30}), group = -1})

-- The halo of the player picks up coins, while the body of the player meets only enemies.
local hero = world:addBody({position = {-200, 0}, shape = physics2d.newCompound({
    {shape = physics2d.newBox({32, 48}), category = kPlayer, mask = kEnemy},
    {shape = physics2d.newCircle(40), category = kPlayer, mask = kPickup, sensor = true},
})})
```

### One-way platforms

A body with a `oneWay` direction blocks only the bodies that touch it from the side the direction points to, and so does a child of a compound that gives its own `oneWay`. The direction is in the space of the body, so it turns with the body. With y pointing down, `{0, -1}` on a body that is not rotated makes a platform: bodies jump through it from below and land on it from above. The same platform turned upside down blocks bodies from below and lets them fall through from above. Setting `body.oneWay = nil` makes the body solid again. The [guide](../2d/physics.md#platforms-to-jump-through-and-drop-through) explains when a body lands on a platform and when it passes.

The method [`body:dropThrough()`](#bodydropthroughseconds) lets a body fall through the platform it stands on. [Characters](#character2d) pass one-way platforms the same way, and [`character:dropThrough()`](#characterdropthroughseconds) drops a character through. Tiled objects and tile shapes whose `oneWay` property is `true` become platforms that point up, as [Tiled collision](#tilecollision2d) describes.

```lua
local physics2d = require('haylen.physics2d')
local input = require('haylen.input')
local scene = require('haylen.scene')

local world, player

scene.push({
    enter = function(self)
        world = physics2d.world(scene.world(self))
        for _, y in ipairs({0, 120, 240}) do
            world:addBody({type = 'static', position = {0, y}, shape = physics2d.newBox({240, 8}), oneWay = {0, -1}})
        end

        player = world:addBody({position = {0, -40}, locks = {rotation = true}, shape = physics2d.newCapsule({0, -12}, {0, 12}, 10)})
    end,
    update = function(self, dt)
        if input.keyPressed('space') then
            player:applyImpulse({0, -player.mass * 600})
        elseif input.keyPressed('down') then
            player:dropThrough()
        end
    end,
    fixedUpdate = function(self, step)
        world:step(step)
    end,
})
```

### Conveyors

A body with a `tangentSpeed` moves the bodies it touches along its surface, at that speed in world units per second, and so does a child of a compound that gives its own `tangentSpeed`. They move clockwise around the body as seen on screen. So a positive speed carries the bodies on top of a platform to the right. Friction decides how fast they catch up.

```lua
local physics2d = require('haylen.physics2d')
local input = require('haylen.input')
local scene = require('haylen.scene')

local world, belt, box

scene.push({
    enter = function(self)
        world = physics2d.world(scene.world(self))
        belt = world:addBody({type = 'static', position = {0, 200}, shape = physics2d.newBox({600, 16}), friction = 0.8, tangentSpeed = 120})
        box = world:addBody({position = {-200, 170}, shape = physics2d.newBox({24, 24})})
    end,
    update = function(self, dt)
        if input.keyPressed('r') then
            belt.tangentSpeed = -belt.tangentSpeed
        end
    end,
    fixedUpdate = function(self, step)
        world:step(step)
    end,
})
```

## Joint2D

A `Joint2D`, named `haylen.Joint2D` in messages, holds two bodies of a world together, or one body to the world. The method [`world:addJoint`](#worldaddjointtype-first-second-options) makes one. Every setting also changes while the joint runs, and a change wakes the bodies of the joint. Every member except `valid` and `destroy` raises `The physics joint was destroyed.` once the joint or one of its bodies is gone. A member that the type of the joint lacks raises a sentence that names the joint types that have it, such as `Only hinges have an angle.`. Two handles of the same joint compare equal with `==`. The [guide](../2d/physics.md#what-a-world-holds) explains which joint suits which object.

### world:addJoint(type, first, second, options)

Makes a joint of the type between the bodies `first` and `second` of this world, or between `first` and the world when `second` is `nil`, and returns it. Every point and axis is a world position as the bodies stand when the joint is made. The angles, positions, limits and motors measure the second body against the first, and the body against the world in a joint to the world. The table `options` is optional, and an unknown key raises `Unknown option "<key>".`. An unknown type raises a bad argument error with `unknown value '<type>'`.

| Type | Holds |
| --- | --- |
| `'fixed'` | The bodies glued at `point`, rigidly or on its `spring`. |
| `'distance'` | The anchors `point` and `secondPoint` apart by `restLength`, which is the distance between them unless the option says otherwise. A `spring` of a positive frequency makes it springy, and `lower` and `upper` let it move freely between a shortest and a longest length, like a rope that goes slack. Its motor changes its length, within the limits or freely without them, and a joint without limits and without a spring holds its `restLength` again once the motor is `'off'`, so a winch stops with a `targetVelocity` of 0. |
| `'hinge'` | The bodies turning around `point`, like a door or a wheel axle. Its angle is 0 in the pose the bodies have when the joint is made. |
| `'slider'` | The bodies moving along `axis` through `point`, like a piston or an elevator, at the angle between them when the joint is made. |
| `'wheel'` | The bodies moving along `axis` through `point` on its `spring` and turning freely, like the suspension of a car. |
| `'target'` | The `point` of the first body pulled on a soft spring toward a target at `secondPoint`, which stays in the world in a joint to the world and moves with the second body otherwise, and which starts at `point` when `secondPoint` is left out. |
| `'motor'` | The second body driven on its `spring` toward the offset and the angle from the first body that it has when the joint is made. |
| `'filter'` | The two bodies kept from colliding with each other, without holding them together. It needs a second body. |

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `point` | Vec2 or `{x, y}` | `{0, 0}` | Where the joint holds the first body, and the second unless `secondPoint` says otherwise. |
| `secondPoint` | Vec2 or `{x, y}` | `point` | Where the joint holds the second body, or the world in a joint to the world. |
| `axis` | Vec2 or `{x, y}` | `{1, 0}` | The axis of a slider or a wheel, which cannot be zero. |
| `lower`, `upper` | number | none | The limits of a hinge in radians, within 0.99 pi of zero, of a slider or a wheel in world units, and the shortest and longest length of a distance joint. Both or neither, and without them a hinge, a slider and a wheel are free. |
| `motor` | table | off | The motor of a hinge, a slider, a wheel or a distance joint, and the most pull of a target or a motor joint, as [Motors](#motors) describes. |
| `spring` | table | rigid | The spring of a fixed joint, a distance joint, a wheel, a target joint or a motor joint, as [Springs](#springs) describes. |
| `friction` | number | `0` | The most torque that holds a hinge, or the most force that holds a slider, in world units, while its `motor` is off or pulls toward a position, beside the spring of that motor. A motor in the state `'velocity'` takes its place. |
| `restLength` | number | `0` | The rest length of a distance joint, which is not negative. Zero keeps the distance between its anchors. |
| `collideConnected` | boolean | `false` | Lets the two bodies keep colliding with each other. |
| `enabled` | boolean | `true` | Whether the joint holds its bodies, as [Letting go and holding again](#letting-go-and-holding-again) describes. |
| `breakForce`, `breakTorque` | number | none | The force or the torque in world units that breaks the joint, as [Breaking joints](#breaking-joints) describes. |

A target joint pulls with a spring of 4 hertz and a damping of 1 when its spring is left at 0, and with a pull that accelerates its body at up to `1000 * pixelsPerMeter` units per second squared when its motor names no `maxForce`. It also keeps its body from spinning around the point it holds, with a torque of a hundredth of its pull at the radius of gyration of the body, the distance from its center of mass at which its whole mass would turn the same way. A motor joint drives its offset and its angle with a spring of 10 hertz and a damping of 1 when its spring is left at 0, which closes most of the gap within a frame, with at most the `maxForce` and the `maxTorque` of its motor.

These errors can happen, and the joint is not made:

- A body that is destroyed or belongs to another world, or one body twice, raises `A joint needs live bodies of this world, and two different ones when it has a second body.`.
- A filter joint without a second body raises `A filter joint needs a second body.`.
- A distance joint shorter than 0.005 meters or with a negative `restLength` raises `A distance joint needs a rest length of at least 0.005 meters.`. That is 0.32 world units at the default 64 pixels per meter, so give a distance joint its anchors or a `restLength`.
- One limit without the other raises `A 2D joint takes both of its limits or neither.`.
- Limits of a joint type without them raise `Only hinges, sliders, wheels and distance joints take limits.`.
- Hinge limits beyond 0.99 pi radians or in the wrong order raise `A hinge needs a lower limit that is not above the upper one, both within 0.99 pi radians of zero.`, and other limits in the wrong order raise `A joint needs finite limits whose lower one is not above the upper one.`.
- A slider or a wheel whose axis is zero raises `A slider or a wheel needs an axis that is not zero.`.
- The errors of [Motors](#motors), [Springs](#springs) and [Breaking joints](#breaking-joints).

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
local ceiling = world:addBody({type = 'static', position = {0, -200}, shape = physics2d.newBox({400, 20})})

local lamp = world:addBody({position = {0, -80}, shape = physics2d.newCircle(16)})
local cord = world:addJoint('distance', ceiling, lamp, {point = {0, -200}, secondPoint = {0, -80}, spring = {frequency = 2, damping = 0.3}})

local bucket = world:addBody({position = {-100, -60}, shape = physics2d.newBox({30, 30})})
local winch = world:addJoint('distance', ceiling, bucket, {point = {-100, -200}, secondPoint = {-100, -60}, lower = 20, upper = 300, motor = {state = 'velocity', targetVelocity = -40, maxForce = 5000}})

local door = world:addBody({position = {100, -150}, shape = physics2d.newBox({10, 80})})
local hinge = world:addJoint('hinge', door, nil, {point = {100, -190}, lower = -1.2, upper = 1.2, motor = {state = 'position', targetPosition = 0.5, spring = {frequency = 1, damping = 1}}})

local lift = world:addBody({position = {-150, -100}, shape = physics2d.newBox({80, 10})})
local piston = world:addJoint('slider', lift, nil, {point = {-150, -100}, axis = {0, 1}, lower = -50, upper = 150, motor = {state = 'velocity', targetVelocity = 40, maxForce = 500}})

local chassis = world:addBody({position = {0, 100}, shape = physics2d.newBox({120, 30})})
local wheel = world:addBody({position = {40, 125}, shape = physics2d.newCircle(18)})
local suspension = world:addJoint('wheel', chassis, wheel, {point = {40, 125}, axis = {0, 1}, spring = {frequency = 4, damping = 0.7}, motor = {state = 'velocity', targetVelocity = 10, maxTorque = 4000}})

local handle = world:addBody({position = {0, 60}, shape = physics2d.newBox({20, 20})})
local glue = world:addJoint('fixed', chassis, handle, {point = {0, 80}, breakForce = handle.mass * 980 * 20})

local ghost = world:addBody({position = {0, 0}, shape = physics2d.newBox({20, 20})})
world:addJoint('filter', ceiling, ghost)
```

### Springs

A spring is a table `{frequency, damping}`: `frequency` is its stiffness in hertz, and `damping` is the ratio of its damping, where 1 stops it without a bounce. A frequency of 0 keeps a fixed joint rigid and turns the spring of a distance joint or a wheel off. A frequency or a damping that is negative or not finite raises `A joint spring needs a finite frequency and damping ratio of zero or more.`.

```lua
glue.spring = {frequency = 24, damping = 0.7}
```

### Motors

A motor is a table `{state, targetVelocity, targetPosition, maxForce, maxTorque, spring}`. Its `state` is `'off'`, `'velocity'`, which drives at `targetVelocity` in radians per second for a hinge or a wheel and in world units per second for a slider or a distance joint, or `'position'`, which drives a hinge or a slider toward `targetPosition` in radians or world units through its `spring`, 2 hertz with a damping of 1 unless it says otherwise. A motor of position comes to rest at its place and takes no `targetVelocity`, while one of [3D physics](physics3d.md#motors) follows it too. A hinge without limits takes the short way to its `targetPosition`, so an angle beyond half a turn stands for the pose it names. A motor of velocity drives with at most `maxForce` along an axis and `maxTorque` around one, in world units, and without a bound when they are left out, while a motor of position pulls as hard as its spring needs. A motor of velocity of any strength stops at the limits of its joint and leaves them at once when it turns around, and a motor of position comes to rest on the limit before a `targetPosition` that lies past it, and goes on once the limits change to reach it. A joint that rests there does not press against the limit, so a push moves it softly off its stop. A hinge with limits turns between them and never the other way around. A target joint pulls with at most `maxForce`, and a motor joint with at most `maxForce` and `maxTorque`, whatever the state.

These errors can happen:

- A target or a most force or torque that is not finite, or a most force or torque below zero, raises `A joint motor needs a finite target velocity and target position, and a finite most force and torque of zero or more.`.
- A motor of position on a joint other than a hinge or a slider raises `Only hinges and sliders drive toward a position.`.
- A motor of position with a `targetVelocity` other than 0 raises `A joint motor in the state "position" drives toward its "targetPosition" alone and takes no "targetVelocity". Leave "targetVelocity" at 0, or drive in the state "velocity".`.
- A motor of position whose spring has a `frequency` of 0 raises `A joint motor in the state "position" drives through its spring, which needs a "frequency" above zero.`.
- A motor of velocity on a joint other than a hinge, a slider, a wheel or a distance joint raises `Only hinges, sliders, wheels and distance joints drive at a velocity.`.

```lua
suspension.motor = {state = 'velocity', targetVelocity = 12, maxTorque = 4000}
```

### Letting go and holding again

A joint whose `enabled` is `false` holds nothing, so its bodies fall, turn and drift freely, and its `force` and `torque` read 0. It keeps its settings and its handle, and it measures from the pose that the bodies had when the joint was made. Set `enabled` to `true` and it holds again. If the bodies moved apart meanwhile, the joint pulls them back together, so bring them close first when they should not jump. The bodies still pass through each other unless `collideConnected` is `true`. A joint of the type `'filter'` lets its bodies collide while it is off.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local world = physics2d.world(nodes.newWorld())
local crane = world:addBody({type = 'kinematic', position = {0, 0}, shape = physics2d.newBox({40, 10})})
local crate = world:addBody({position = {0, 40}, shape = physics2d.newBox({30, 30})})
local hook = world:addJoint('distance', crane, crate, {point = {0, 5}, secondPoint = {0, 25}})

-- The crane drops the crate, and picks it up again once its hook is over it.
hook.enabled = false
print(hook.enabled, hook.valid) -- false true
```

### Breaking joints

A joint with a `breakForce` breaks once the force it applies to hold its bodies reaches that value. A joint with a `breakTorque` breaks once its torque reaches that value. Both are in world units, and a negative one raises `A joint needs a break force and a break torque of zero or more.`. The backend `box2d` checks the load in every sub-step, so a short jolt within a step breaks the joint too. The step that loads the joint to its limit destroys it after the simulation advances the bodies, and the world reports the event [`jointBreak`](#jointbreakjoint-info) of `world:on` once for it, in the order of the joints. Without a listener the joint breaks all the same.

```lua
local physics2d = require('haylen.physics2d')
local scene = require('haylen.scene')

local world, shelf, bracket, anvil

scene.push({
    enter = function(self)
        world = physics2d.world(scene.world(self))
        shelf = world:addBody({position = {0, 40}, shape = physics2d.newBox({80, 10})})
        bracket = world:addJoint('fixed', shelf, nil, {point = {0, 0}, breakForce = shelf.mass * 980 * 5})
        anvil = world:addBody({position = {0, -200}, shape = physics2d.newBox({40, 40}), density = 20})

        world:on('jointBreak', function(joint, info)
            print(joint == bracket, joint.valid, info.first == shelf, info.second, info.force)
        end)
    end,
    fixedUpdate = function(self, step)
        world:step(step)
    end,
})
```

### joint:setLimits(lower, upper)

Changes both limits of a hinge, a slider, a wheel or a distance joint at once and turns them on, so the lower one never passes the upper one between two writes. The limits follow the option `lower` and `upper` of [`world:addJoint`](#worldaddjointtype-first-second-options), and they raise its errors.

```lua
hinge:setLimits(-0.5, 0.5)
```

### joint:destroy()

Removes the joint, so its bodies move on their own again. Destroying a joint twice does nothing. Destroying one of its bodies destroys the joint too.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
local b = world:addBody({position = {50, 0}, shape = physics2d.newCircle(10)})
local link = world:addJoint('fixed', b, nil, {point = {50, 0}})
link:destroy()
print(link.valid)
```

### Joint2D properties

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `valid` | boolean | read | Whether the joint, its bodies and its world live. |
| `type` | string | read | The type of the joint, such as `'hinge'`. |
| `first`, `second` | Body2D | read | The bodies of the joint, `second` `nil` for a joint to the world. |
| `enabled` | boolean | read and write | Whether the joint holds its bodies, as [Letting go and holding again](#letting-go-and-holding-again) describes. |
| `point`, `secondPoint` | Vec2 | read | Where the joint holds its first body and its second body, or the world, now, in world units. Draw a rope or a spring between them. |
| `force`, `torque` | number | read | The size of the force and of the torque that held the joint in the last step, in world units. |
| `linearSeparation`, `angularSeparation` | number | read | How far the anchors drifted apart in world units and the angle from what the joint holds in radians, which grow while a joint stretches. |
| `constraintSpring` | table | read and write | The spring `{frequency, damping}` that holds the joint together, 60 hertz with a damping of 2 by default. Lower values make the joint soft. A frequency that is not positive or a negative damping raises `A joint needs a constraint spring of a positive frequency and a finite damping ratio of zero or more.`. |
| `breakForce`, `breakTorque` | number or nil | read and write | The options of the same names, `nil` for a joint that never breaks from them. |
| `target` | Vec2 | read and write | The target of a target joint, as [`joint.target`](#jointtarget) describes. |
| `angle` | number | read | The angle of a hinge from the pose at creation, in radians. |
| `position` | number | read | The position of a slider along its axis, in world units. |
| `length` | number | read | The distance between the anchors of a distance joint. |
| `friction` | number | read and write | The option `friction` of a hinge or a slider. A friction below zero raises `The friction of a 2D joint must be a finite number of zero or more.`. |
| `restLength` | number | read and write | The option `restLength` of a distance joint, which raises its error, also for 0. A spring whose rest length lies past a limit rests on that limit. |
| `lower`, `upper` | number | read | The limits of a hinge, a slider, a wheel or a distance joint, which [`joint:setLimits`](#jointsetlimitslower-upper) changes. |
| `motor` | table | read and write | The option `motor` of a hinge, a slider, a wheel, a distance joint, a target joint or a motor joint. |
| `motorForce` | number | read | The force the motor of velocity of a slider or a distance joint applied in the last step, and 0 for a motor of position, whose spring pulls. |
| `motorTorque` | number | read | The torque the motor of velocity of a hinge or a wheel applied in the last step, and 0 for a motor of position, whose spring pulls. |
| `spring` | table | read and write | The option `spring` of a fixed joint, a distance joint, a wheel, a target joint or a motor joint. |
| `linearOffset`, `angularOffset` | Vec2, number | read and write | The offset of the second body of a motor joint in the space of the first, and the angle between them, which the joint drives toward. The angle reads back between -pi and pi. A value that is not finite raises `A motor joint needs a finite linear offset.` or `A motor joint needs a finite angular offset.`. |

A member that the joint type lacks raises one of these sentences: `Only target joints have a target.`, `Only hinges have an angle.`, `Only sliders have a position.`, `Only distance joints have a length.`, `Only distance joints have a rest length.`, `Only hinges, sliders, wheels and distance joints have limits.`, `Only hinges, sliders, wheels, distance joints, target joints and motor joints have a motor.`, `Only sliders and distance joints report a motor force.`, `Only hinges and wheels report a motor torque.`, `Only fixed, distance, wheel, target and motor joints have a spring.` or `Only motor joints have offsets.`.

```lua
local physics2d = require('haylen.physics2d')
local graphics2d = require('haylen.graphics2d')
local input = require('haylen.input')
local scene = require('haylen.scene')

local world, lever, hinge, hook, cable

scene.push({
    enter = function(self)
        world = physics2d.world(scene.world(self))
        lever = world:addBody({position = {60, 0}, shape = physics2d.newBox({120, 10})})
        hinge = world:addJoint('hinge', lever, nil, {motor = {state = 'position', spring = {frequency = 3, damping = 0.5}}})
        hook = world:addBody({position = {0, 100}, shape = physics2d.newCircle(10)})
        cable = world:addJoint('distance', hook, nil, {point = {0, 100}, secondPoint = {0, 0}, lower = 1, upper = 100})
    end,
    update = function(self, dt)
        if input.keyPressed('up') then
            hinge.motor = {state = 'position', targetPosition = -1, spring = {frequency = 3, damping = 0.5}}
        elseif input.keyPressed('down') then
            hinge.motor = {state = 'position', targetPosition = 0.5, spring = {frequency = 3, damping = 0.5}}
        end
        if input.keyDown('space') then
            cable:setLimits(1, math.max(20, cable.upper - 100 * dt))
        end
    end,
    fixedUpdate = function(self, step)
        world:step(step)
    end,
    render = function(self)
        graphics2d.beginScreen()
        graphics2d.drawText(nil, string.format('Angle %.2f, cable %.0f', hinge.angle, cable.length), 40, 40, {size = 28})
    end,
})
```

#### joint.target

The target of a target joint, which a write moves and which takes a `Vec2` or `{x, y}`. A target that is not finite raises `A target joint needs a finite target.`. This scene drags a crate with the mouse. The [grabber](#grabber2d) drags bodies this way, with a pull sized for everything joined to the body it holds.

```lua
local physics2d = require('haylen.physics2d')
local graphics2d = require('haylen.graphics2d')
local input = require('haylen.input')
local scene = require('haylen.scene')

local world, crate, drag

scene.push({
    enter = function(self)
        world = physics2d.world(scene.world(self))
        crate = world:addBody({position = {0, 0}, shape = physics2d.newBox({32, 32})})
        drag = nil
        self.camera = graphics2d.newCamera()
    end,
    update = function(self, dt)
        local x, y = self.camera:screenToWorld(input.mousePosition())
        if input.mousePressed() then
            drag = world:addJoint('target', crate, nil, {point = {x, y}})
        elseif input.mouseReleased() and drag then
            drag:destroy()
            drag = nil
        elseif drag then
            drag.target = {x, y}
        end
    end,
    fixedUpdate = function(self, step)
        world:step(step)
    end,
})
```

## RayBatch2D

A `RayBatch2D`, named `haylen.RayBatch2D` in messages, holds rays that [`world:raycastBatch()`](#worldraycastbatchbatch-filter) and [`world:raycastBatchAsync()`](#worldraycastbatchasyncbatch-filter) cast together, with the closest hit of each ray from the last cast. The function `physics2d.newRayBatch` makes one. Rays count from 1. An index outside the batch raises a bad argument error with `the ray index is outside the batch`. The batch keeps its buffers, so casting the same number of rays again reuses them. The rays and the hits also move through a [`FloatBuffer`](collections.md#float-buffers) of [`haylen.collections`](collections.md) in one call each, so thousands of rays need no call and no table for each one. A change to a batch that a world casts in the background raises `A 2D physics world casts the ray batch now, so it takes no change until the cast ends.`, and reading its hits then raises `A 2D physics world casts the ray batch now, so its hits are ready once the cast ends.`, since the threads of the cast write them.

### batch:setRay(index, ray)

Sets the ray at `index` to a copy of a [`Ray2D`](math.md#ray2d).

```lua
local physics2d = require('haylen.physics2d')
local m = require('haylen.math')

local batch = physics2d.newRayBatch(2)
batch:setRay(1, m.ray2d({0, 0}, {1, 0}, 300))
batch:setRay(2, m.ray2dBetween({0, 0}, {0, 300}))
```

### batch:ray(index)

Returns a copy of the ray at `index` as a `Ray2D`.

```lua
local physics2d = require('haylen.physics2d')
local m = require('haylen.math')

local batch = physics2d.newRayBatch(1)
batch:setRay(1, m.ray2dBetween({10, 20}, {300, 20}))
local ray = batch:ray(1)
print(ray.origin, ray.length) -- Vec2(10.0, 20.0) 290.0
```

### batch:hit(index)

Returns the [hit table](#hit-tables) of the ray at `index` from the last cast, or `nil` when it hit nothing or when no world cast the batch yet. It makes a table, so read many hits with `batch:readHits` instead.

```lua
local physics2d = require('haylen.physics2d')
local m = require('haylen.math')
local scene = require('haylen.scene')

local world, rock, agents, sensors

scene.push({
    enter = function(self)
        world = physics2d.world(scene.world(self), {gravity = {0, 0}})
        rock = world:addBody({type = 'static', position = {150, 0}, shape = physics2d.newCircle(30)})

        agents = {{x = 0, y = 0}, {x = 0, y = 80}, {x = 300, y = 0}}
        sensors = physics2d.newRayBatch(#agents)
    end,
    update = function(self, dt)
        for index, agent in ipairs(agents) do
            sensors:setRay(index, m.ray2d({agent.x, agent.y}, {1, 0}, 200))
        end
        world:raycastBatch(sensors)
        for index, agent in ipairs(agents) do
            local hit = sensors:hit(index)
            agent.blockedAhead = hit and hit.distance or nil
        end
    end,
})
```

### batch:body(index)

Returns the body that the ray at `index` hit in the last cast, or `nil`.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')
local m = require('haylen.math')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld, {gravity = {0, 0}})
local rock = world:addBody({type = 'static', position = {150, 0}, shape = physics2d.newCircle(30)})
local batch = physics2d.newRayBatch(1)
batch:setRay(1, m.ray2d({0, 0}, {1, 0}, 300))
world:raycastBatch(batch)
print(batch:body(1) == rock) -- true
```

### batch:writeRays(buffer, first)

Sets every ray of the batch from a `FloatBuffer`, five floats for each ray in order: the `x` and `y` of its origin, the `x` and `y` of its direction and its length. It reads from the value `first` of the buffer on, 1 by default. A direction must have a length of one, and a length of `math.huge` makes a ray without end, which `world:raycastBatch` checks when it casts. A buffer with fewer values raises `The rays of a ray batch take five floats for each ray: the origin, the direction and the length.`, and a `first` outside the buffer raises a bad argument error with `the first position is outside the buffer`.

```lua
local collections = require('haylen.collections')
local physics2d = require('haylen.physics2d')

local batch = physics2d.newRayBatch(2)
local rays = collections.newFloatBuffer(10)
rays:set(1, 0, 0, 1, 0, 300)
rays:set(6, 0, 0, 0, 1, 300)
batch:writeRays(rays)
print(batch:ray(2).direction) -- Vec2(0.0, 1.0)
```

### batch:readHits(buffer, first)

Copies the hit of every ray from the last cast into a `FloatBuffer`, six floats for each ray in order: `1` for a hit and `0` for a miss, the distance, the `x` and `y` of the point and the `x` and `y` of the normal. A miss writes six zeros. It writes from the value `first` of the buffer on, 1 by default. A buffer with fewer values raises `The hits of a ray batch take six floats for each ray: whether it hit, the distance, the point and the normal.`, and a `first` outside the buffer raises a bad argument error with `the first position is outside the buffer`.

```lua
local collections = require('haylen.collections')
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')
local m = require('haylen.math')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld, {gravity = {0, 0}})
local rock = world:addBody({type = 'static', position = {150, 0}, shape = physics2d.newCircle(30)})
local batch = physics2d.newRayBatch(2)
batch:setRay(1, m.ray2d({0, 0}, {1, 0}, 300))
batch:setRay(2, m.ray2d({0, 0}, {-1, 0}, 300))
world:raycastBatch(batch)

local hits = collections.newFloatBuffer(batch.size * 6)
batch:readHits(hits)
print(hits[1], hits[7]) -- 1.0 0.0
```

### RayBatch2D properties

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `size` | integer | read and write | Number of rays. Growing the batch adds rays of length zero and keeps the rays it holds. A size past 1048576 raises `A ray batch holds at most 1048576 rays.`. |
| `casting` | boolean | read | Whether a world casts the batch in the background now. |

```lua
local physics2d = require('haylen.physics2d')

local batch = physics2d.newRayBatch(4)
batch.size = 8
print(batch.size) -- 8
```

## Character2D

A `Character2D`, named `haylen.Character2D` in messages, is a kinematic character. The method `world:addCharacter` makes one. The [guide](../2d/physics.md#characters-on-slopes-and-steps) explains why a character makes a better hero than a dynamic body. Two values of the same character compare equal with `==`.

### world:addCharacter(options)

Creates a `Character2D`: an upright capsule or a circle that moves by the distances the app asks for, and slides along what it hits, without the solver pushing it around. It does all of this:

- It stands still on slopes up to `maxSlopeAngle` and keeps its speed along them.
- It steps onto ledges up to `stepHeight`.
- It sticks to the floor over crests and down slopes within `floorDistance`.
- It rides the bodies it stands on.
- It stops at ceilings and walls.
- It passes [one-way platforms](#one-way-platforms) from their closed side and lands on their open side, like bodies do.
- It pushes the dynamic bodies it walks into with its `strength`.

The part that collides covers the character above its step height. A ray under its middle finds the ground, so steps rise under it smoothly. Once its middle passed the edge of a platform, its round bottom rests on the edge until the edge is steeper under it than `maxSlopeAngle`. A kinematic body of that part follows the character, so other bodies collide with it too. The character passes through sensors. The table `options` needs `shape`, and an unknown key raises `Unknown option "<key>".`. Without a shape it raises `A 2D character needs the option "shape", such as "physics2d.newCapsule({0, -12}, {0, 12}, 12)".`.

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `shape` | CollisionShape2D | required | A circle, or a capsule whose ends lie on the vertical line through its origin. A capsule that stands above its origin puts the feet of the character at its position. |
| `position` | Vec2 | `{0, 0}` | Where the origin of the shape stands. |
| `maxSlopeAngle` | number | `0.87` | Steepest ground in radians that the character stands on and walks up, about 50 degrees. |
| `stepHeight` | number | `0` | Highest ledge the character steps onto, counted from the lowest point of the shape. |
| `floorDistance` | number | `8` | How far below its feet the character sticks to the floor, while it does not move up. |
| `strength` | number | `20000` | The most force in world units with which the character pushes the dynamic bodies it walks into, at the height of its middle. |
| `category`, `mask`, `group` | integer | `1`, all bits, `0` | Collision filter of the character and of its body. |

These errors can happen:

- Another kind of shape raises `A 2D character takes a circle or an upright capsule as its shape.`, and a capsule that leans or stands beside its origin raises `The capsule of a 2D character stands upright, with both ends on the vertical line through its origin.`.
- A radius of 0.01 meters or less, a negative step height, or a shape that leaves less than twice its radius above the step height raise `A character needs a radius of more than 0.01 meters, a step height of zero or more and a shape that leaves twice its radius above the step height.`.
- A negative strength raises `A character needs a strength of zero or more.`.
- A bad `maxSlopeAngle` or `floorDistance` raises the errors of [Character2D properties](#character2d-properties).

Move the character once per fixed step, before `world:step()`. Add gravity to its velocity, clip the velocity against what it hit, move by the velocity times the step and clip again, as the example does. Its body follows it by velocity over the step, so what the body touches is pushed instead of shoved apart. The example draws the hero where [`body:renderTransform`](#bodyrendertransform) puts its body, so it moves evenly on a display of any rate.

```lua
local physics2d = require('haylen.physics2d')
local graphics2d = require('haylen.graphics2d')
local input = require('haylen.input')
local scene = require('haylen.scene')

local world, ground, ledge, shelf, hero, camera

scene.push({
    enter = function(self)
        world = physics2d.world(scene.world(self), {interpolate = true})
        ground = world:addBody({type = 'static', shape = physics2d.newChain({{-800, 300}, {0, 300}, {300, 150}, {800, 150}})})
        ledge = world:addBody({type = 'static', position = {-300, 292}, shape = physics2d.newBox({100, 16})})
        shelf = world:addBody({type = 'static', position = {-500, 180}, shape = physics2d.newBox({160, 8}), oneWay = {0, -1}})
        hero = world:addCharacter({shape = physics2d.newCapsule({0, -14}, {0, 14}, 14), position = {-600, 260}, stepHeight = 20, maxSlopeAngle = math.rad(50)})
        camera = graphics2d.newCamera()
        self.velocity = {x = 0, y = 0}
        self.jump = false
    end,
    update = function(self, dt)
        if input.keyPressed('space') then
            self.jump = true
        elseif input.keyPressed('down') then
            hero:dropThrough()
        end
    end,
    fixedUpdate = function(self, step)
        local direction = (input.keyDown('right') and 1 or 0) - (input.keyDown('left') and 1 or 0)
        local vy = self.velocity.y + 980 * step
        if self.jump and hero.onGround then
            vy = -560 + hero:ground().velocity.y
        end
        self.jump = false
        self.velocity = hero:clip({direction * 260, vy})
        hero:move(self.velocity * step)
        self.velocity = hero:clip(self.velocity)
        world:step(step)
    end,
    render = function(self)
        graphics2d.beginWorld(camera)
        local place = hero.body:renderTransform()
        graphics2d.drawRect({place.x - 14, place.y - 28, 28, 56}, hero.onGround and '#FF60A0FF' or '#FFFFA060')
        world:debugDraw()
    end,
})
```

### character:move(delta)

Moves the character by the distance `delta`, a `Vec2` or `{x, y}` in world units, sliding along what it hits, and returns how far it went as a `Vec2`. On walkable ground, a downward part of the distance, such as gravity, holds the character on the ground instead of sliding it down. The sideways part follows the ground at its full length, and an upward part leaves the ground. The ground the character stands on carries it by the way that the ground goes in the coming step, so the character and a lift arrive together once the world stepped. A distance that is not finite raises `A character moves by a vector of two finite numbers.`.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
local floor = world:addBody({type = 'static', position = {0, 100}, shape = physics2d.newBox({800, 20})})
local hero = world:addCharacter({shape = physics2d.newCapsule({0, -12}, {0, 12}, 12), position = {0, 60}})
local moved = hero:move({40, 10})
print(moved.x, moved.y, hero.onGround)
```

### character:clip(velocity)

Returns `velocity`, a `Vec2` or `{x, y}`, without what pushes into the ground, the walls and the ceilings of the last move, as a `Vec2`. This stops a fall on landing and a jump at a ceiling. The speed toward dynamic bodies stays, because the character pushes them.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
local floor = world:addBody({type = 'static', position = {0, 100}, shape = physics2d.newBox({800, 20})})
local hero = world:addCharacter({shape = physics2d.newCapsule({0, -12}, {0, 12}, 12), position = {0, 60}})
hero:move({0, 20})
local velocity = hero:clip({120, 400})
print(velocity.x, velocity.y) -- The fall stops on the floor.
```

### character:ground()

Returns where the character stands as a table with these fields, read from the last move:

| Field | Type | Meaning |
| --- | --- | --- |
| `state` | string | `'onGround'` on ground it can climb, `'onSteepGround'` on ground steeper than `maxSlopeAngle`, and `'inAir'` with nothing under its feet. |
| `position` | Vec2 | The point under the feet. |
| `normal` | Vec2 | The normal of the ground, which faces the character, `{0, -1}` in the air. |
| `velocity` | Vec2 | The velocity of the ground at that point, which a jump from a moving platform adds. |
| `body` | Body2D or nil | The body the character stands on, or `nil` without one. |

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
local platform = world:addBody({type = 'kinematic', position = {0, 100}, linearVelocity = {60, 0}, shape = physics2d.newBox({200, 20})})
local hero = world:addCharacter({shape = physics2d.newCapsule({0, -12}, {0, 12}, 12), position = {0, 60}})
hero:move({0, 10})
local ground = hero:ground()
print(ground.state, ground.body == platform, ground.velocity.x)
```

### character:switchShape(shape)

Switches to another shape around the same position unless the new shape overlaps the geometry around the character, and returns whether it switched, so a character that crouched under a low ceiling stays crouched until it walks out from under it. The velocity, the ground, a drop through a platform and the body stay, and a [saved state](../2d/physics.md#snapshots-and-rollback) brings the shape back that the character had. One-way platforms leave room for the new shape. A shape that a character does not take raises the errors of [`world:addCharacter`](#worldaddcharacteroptions).

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local standing = physics2d.newCapsule({0, -42}, {0, -14}, 14)
local crouched = physics2d.newCapsule({0, -18}, {0, -14}, 14)
local world = physics2d.world(nodes.newWorld())
local ceiling = world:addBody({type = 'static', position = {200, -70}, shape = physics2d.newBox({100, 60})})
local hero = world:addCharacter({shape = standing})
print(hero:switchShape(crouched)) -- true
hero.position = {200, 0}
print(hero:switchShape(standing)) -- false, the ceiling hangs over the hero.
```

### character:dropThrough(seconds)

Lets the character pass every one-way platform for `seconds`, 0.2 by default. After that, it still passes the platform it is inside until it leaves it. So the character drops through the platform it stands on. A negative or infinite time raises `A physics body drops through one-way platforms for a finite time of zero or more.`.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')
local input = require('haylen.input')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
local hero = world:addCharacter({shape = physics2d.newCapsule({0, -12}, {0, 12}, 12)})
if input.keyPressed('down') and hero.onGround then
    hero:dropThrough(0.25)
end
```

### character:destroy()

Destroys the body of the character. After that the character stops moving.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
local hero = world:addCharacter({shape = physics2d.newCapsule({0, -12}, {0, 12}, 12)})
hero:destroy()
print(hero.valid) -- false
```

### Character2D properties

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `position` | Vec2 | read and write | Where the origin of the shape stands. Writing takes a `Vec2` or `{x, y}` and teleports the character and its body. |
| `x`, `y` | number | read | The position as numbers. |
| `onGround` | boolean | read | Whether the character stands on ground it can climb. |
| `onWall`, `onCeiling` | boolean | read | Whether the character touches a wall or a ceiling. |
| `body` | Body2D | read | The kinematic body that follows the character. |
| `shape` | CollisionShape2D | read | The shape, which `switchShape` changes. |
| `stepHeight` | number | read | The highest ledge the character steps onto. |
| `maxSlopeAngle` | number | read and write | The steepest walkable ground in radians. |
| `floorDistance` | number | read and write | How far below its feet the character sticks to the floor. |
| `strength` | number | read | The most force with which the character pushes dynamic bodies. |
| `valid` | boolean | read | The value is `false` once the character was destroyed. |

These errors can happen:

- A position that is not finite raises `The position of a 2D body must be a vector of two finite numbers.`.
- A slope that is negative or not below half pi radians raises `A character needs a slope of zero or more and below half pi radians.`.
- A floor distance that is negative or not finite raises `A character needs a finite floor distance of zero or more.`.
- Every member except `valid` and `destroy` raises `The character was destroyed.` once the character is destroyed.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
local hero = world:addCharacter({shape = physics2d.newCapsule({0, -14}, {0, 14}, 14), position = {100, 0}})
hero.position = {200, 50}
hero.maxSlopeAngle = math.rad(40)
print(hero.x, hero.y, hero.shape.radius, hero.stepHeight, hero.onWall, hero:ground().body)
```

## RigidCharacter2D

A `RigidCharacter2D`, named `haylen.RigidCharacter2D` in messages, is a character that is a dynamic body of its world with its rotation locked, so the solver moves it: gravity pulls it, bodies push it and it pushes them by its mass. It tells the ground it stands on as a [`Character2D`](#character2d) does. It neither climbs steps nor sticks to the floor, which a `Character2D` does. The [guide](../2d/physics.md#characters-on-slopes-and-steps) explains which one suits what. Its world keeps it until it is destroyed or the world ends. Two values of the same character compare equal with `==`. Every member but `valid` and `destroy` raises `The 2D rigid character was destroyed.` once it is gone.

### world:addRigidCharacter(options)

Makes a rigid character of the world. The table `options` needs `shape`, and an unknown key raises `Unknown option "<key>".`. Without a shape it raises `A 2D rigid character needs the option "shape", such as "physics2d.newCapsule({0, -12}, {0, 12}, 12)".`.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `shape` | CollisionShape2D | required | The shape, which needs an area. A capsule that stands above the origin of its body puts the feet of the character at its position. |
| `position` | Vec2 | `{0, 0}` | Where the character starts. |
| `maxSlopeAngle` | number | `0.87` | The steepest slope in radians that the character stands on, about 50 degrees. |
| `mass`, `friction`, `gravityScale` | number | `70`, `0.2`, `1` | The mass in kilograms, the friction and the gravity scale of its body. A low friction lets it slide down a wall that it pushes against. |
| `category`, `mask`, `group` | integer | `1`, all bits, `0` | The collision filter of its body, as [collision filtering](#collision-filtering) describes. |

- A segment or a chain raises `A 2D rigid character needs a shape with an area, such as a capsule.`.
- A mass of zero or less, or a friction or gravity scale that is negative, raises `The mass of a 2D rigid character must be a finite number above zero, and its friction and gravity scale finite numbers of zero or more.`.
- A slope out of range raises `A character needs a slope of zero or more and below half pi radians.`.

```lua
local input = require('haylen.input')
local physics2d = require('haylen.physics2d')
local scene = require('haylen.scene')

local standing = physics2d.newCapsule({0, -44}, {0, -12}, 12)
local crouched = physics2d.newCapsule({0, -16}, {0, -12}, 12)
local world, hero

scene.push({
    enter = function(self)
        world = physics2d.world(scene.world(self))
        world:addBody({type = 'static', position = {0, 300}, shape = physics2d.newBox({1600, 40})})
        world:addBody({position = {200, 260}, shape = physics2d.newBox({40, 40}), density = 5})
        hero = world:addRigidCharacter({shape = standing, position = {0, 280}, mass = 80})
    end,
    fixedUpdate = function(self, step)
        local direction = (input.keyDown('right') and 1 or 0) - (input.keyDown('left') and 1 or 0)
        local fall = hero.velocity.y
        if hero.onGround and input.keyDown('space') then
            fall = hero:ground().velocity.y - 480
        end
        hero.velocity = {direction * 220, fall}
        hero:switchShape(input.keyDown('down') and crouched or standing)
        world:step(step)
    end,
})
```

### rigidCharacter:switchShape(shape)

Switches to another shape unless the new shape overlaps the geometry around the character, and returns whether it switched, so a character that crouched under a low ceiling stays crouched until it walks out. The mass stays.

### rigidCharacter:ground()

Returns where the character stands, the table of [`character:ground`](#characterground), as the last step left it. So a character that was just made stands in the air until the world steps.

### rigidCharacter:destroy()

Takes the body of the character out of the world at once. Destroying a destroyed character does nothing.

### RigidCharacter2D properties

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `velocity` | Vec2 | read and write | The velocity of its body, which gravity and contacts change in every step, so an app that walks it keeps the vertical part that gravity gave it. |
| `position` | Vec2 | read and write | Where the character stands. Writing teleports it. |
| `x`, `y` | number | read | The position as numbers. |
| `onGround` | boolean | read | Whether the character stands on ground it can climb. |
| `shape` | CollisionShape2D | read | The shape, which `switchShape` changes. |
| `body` | Body2D | read | Its dynamic body, whose mass, friction, gravity scale, filter, events and data change through it. The character ends with its body. |
| `maxSlopeAngle` | number | read and write | The option of the same name. |
| `valid` | boolean | read | Whether the character and its world live. |

## Rope2D

A `Rope2D`, named `haylen.Rope2D` in messages, is a chain of segments joined by hinges. The functions `world:addRope` and `world:addBridge` make one.

### world:addRope(options)

Builds a chain of segments from `start` to `end`, joined by hinges, and returns a `Rope2D`. An end can hang from a body. An end can also be pinned in place by a hinge to the world. The table `options` is required, and an unknown key raises `Unknown option "<key>".`.

With `limitLength`, on by default, a slack distance joint between the two ends keeps the rope from stretching past its length. A chain of hinges alone stretches under a load much heavier than its segments. The limit goes in the next step after any other joint of the rope is destroyed, breaks or goes with its segment. So the pieces of a cut rope fall apart.

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `start`, `end` | Vec2 | `{0, 0}` | Ends of the rope in world units. Lua names the key `end` as `['end']`. |
| `segments` | integer | `10` | Number of segments. |
| `thickness` | number | `4` | Width of each segment. |
| `density`, `friction` | number | `1`, `0.6` | Material of the segments. |
| `linearDamping`, `angularDamping` | number | `0`, `0.5` | Damping of the segments, which calms the swing. |
| `planks` | boolean | `false` | Makes the segments boxes instead of capsules. |
| `pinStart`, `pinEnd` | boolean | `false` | Pins an end that has no body to the world with a hinge. |
| `limitLength` | boolean | `true` | Adds the slack joint that keeps the rope from stretching past its length while the rope is whole. |
| `startBody`, `endBody` | Body2D | `nil` | Hangs an end from a body, at the end point. |
| `category`, `mask`, `group` | integer | `1`, all bits, `0` | Collision filter of the segments. |

These errors can happen, and a rope that fails leaves none of its bodies in the world:

- A rope with a segment count outside 1 to 4096, with both ends in the same place or without thickness raises `A rope needs from 1 to 4096 segments, two distinct ends and a positive thickness.`.
- An invalid material or damping raises the errors of the options of [`world:addBody`](#worldaddbodyoptions).
- An end body that is destroyed or belongs to another world raises `A joint needs live bodies of this world, and two different ones when it has a second body.`.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
local lamp = world:addBody({position = {0, 150}, shape = physics2d.newCircle(12), density = 20})
local rope = world:addRope({start = {0, 0}, ['end'] = {0, 150}, segments = 12, pinStart = true, endBody = lamp})
print(#rope:bodies(), #rope:joints()) -- 12 14
```

### world:addBridge(options)

Builds a rope of planks with both ends pinned, unless the options give bodies for them, which makes a rope bridge. It takes the options of `world:addRope`.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
local bridge = world:addBridge({start = {-200, 100}, ['end'] = {200, 100}, segments = 16, thickness = 8})
print(#bridge:joints()) -- 17
```

### rope:bodies()

Returns the list of the segment bodies, from the start of the rope to its end.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
local rope = world:addRope({start = {0, 0}, ['end'] = {200, 0}, segments = 8, pinStart = true})
for _, segment in ipairs(rope:bodies()) do
    segment.data = {rope = true}
end
```

### rope:joints()

Returns the list of the joints of the rope: the joints between segments, then the joints that hang the ends, and last the length limit, which a rope has unless the world holds both of its ends, as those of a bridge. Destroying a joint of the list cuts the rope there, and the length limit goes in the next step.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
local rope = world:addRope({start = {0, 0}, ['end'] = {0, 200}, segments = 10, pinStart = true})
-- Cuts the rope in the middle.
rope:joints()[5]:destroy()
```

### rope:segments()

Returns a table `{position, rotation, length}` for each segment, which places a sprite at its center.

```lua
local physics2d = require('haylen.physics2d')
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local world, rope, camera

scene.push({
    enter = function(self)
        world = physics2d.world(scene.world(self))
        rope = world:addRope({start = {0, 0}, ['end'] = {200, 0}, segments = 10, pinStart = true})
        camera = graphics2d.newCamera()
    end,
    fixedUpdate = function(self, step)
        world:step(step)
    end,
    render = function(self)
        graphics2d.beginWorld(camera)
        for _, segment in ipairs(rope:segments()) do
            graphics2d.draw(graphics.whiteTexture(), segment.position.x, segment.position.y, {width = segment.length, height = 4, rotation = segment.rotation, color = '#FF8D6E63'})
        end
    end,
})
```

### rope:points()

Returns the ends of the segments in order, as `Vec2` values, which draw the rope as a line.

```lua
local physics2d = require('haylen.physics2d')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local world, rope, camera

scene.push({
    enter = function(self)
        world = physics2d.world(scene.world(self))
        rope = world:addRope({start = {0, 0}, ['end'] = {200, 0}, segments = 10, pinStart = true})
        camera = graphics2d.newCamera()
    end,
    fixedUpdate = function(self, step)
        world:step(step)
    end,
    render = function(self)
        graphics2d.beginWorld(camera)
        graphics2d.drawPolyline(rope:points(), 3, '#FF8D6E63')
    end,
})
```

### rope:destroy()

Removes the segments and their joints.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
local rope = world:addRope({start = {0, 0}, ['end'] = {0, 120}, pinStart = true})
rope:destroy()
print(rope.valid) -- false
```

### Rope2D properties

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `valid` | boolean | read | The value is `false` once a segment was destroyed. |
| `segmentLength` | number | read | Length of each segment. |

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
local rope = world:addRope({start = {0, 0}, ['end'] = {0, 200}, segments = 10})
print(rope.segmentLength, rope.valid) -- 20.0 true
```

## Ragdoll2D

A `Ragdoll2D`, named `haylen.Ragdoll2D` in messages, is a human figure seen from the side. The function `world:addRagdoll` makes one. Two values of the same ragdoll compare equal with `==`.

### world:addRagdoll(options)

Builds a figure of eleven capsules joined by hinges, with the angle limits of real joints, and returns a `Ragdoll2D`. Its parts share a negative collision group, so they never collide with each other. They collide with the rest of the world through the category and mask of the options. Two figures with the same group pass through each other, so figures that should collide take a negative group each.

Every joint resists bending with a motor that aims at no motion, whose torque comes from `stiffness`. At 1, a joint holds the limb below it straight out against standard gravity, [`m.standardGravity`](math.md#mstandardgravity) of `haylen.math`, whatever the height of the figure and the scale of the world. At 0, the figure is limp. The table `options` is optional, and an unknown key raises `Unknown option "<key>".`.

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `position` | Vec2 | `{0, 0}` | Center of the hips. |
| `height` | number | `128` | Height from the top of the head to the feet. |
| `density`, `friction` | number | `1`, `0.6` | Material of the parts. |
| `stiffness` | number | `0.2` | How much the joints resist bending, from 0 to 1. |
| `category`, `mask` | integer | `1`, all bits | Collision filter of the parts against the rest of the world. |
| `group` | integer | `-1` | Negative collision group of the parts. |
| `linearVelocity` | Vec2 | `{0, 0}` | Starting velocity of every part. |

A height that is not positive, a group that is not negative or a stiffness outside 0 to 1 raise `A ragdoll needs a positive height, a negative collision group and a stiffness from 0 to 1.`. An invalid material raises the error of the [body options](#worldaddbodyoptions), without leaving any part in the world.

```lua
local physics2d = require('haylen.physics2d')
local scene = require('haylen.scene')

local world, ground, limp, stiff

scene.push({
    enter = function(self)
        world = physics2d.world(scene.world(self))
        ground = world:addBody({type = 'static', position = {0, 300}, shape = physics2d.newBox({1000, 20})})
        limp = world:addRagdoll({position = {-100, 100}, height = 120, stiffness = 0, linearVelocity = {200, 0}})
        stiff = world:addRagdoll({position = {100, 100}, height = 120, stiffness = 0.6, group = -2})
        stiff:body('head'):applyImpulse({-stiff.mass * 100, 0})
    end,
    fixedUpdate = function(self, step)
        world:step(step)
    end,
})
```

### ragdoll:body(part)

Returns the body of one part. The parts are `head`, `chest`, `hips`, `upperArmLeft`, `lowerArmLeft`, `upperArmRight`, `lowerArmRight`, `upperLegLeft`, `lowerLegLeft`, `upperLegRight` and `lowerLegRight`. Another name raises a bad argument error with `unknown ragdoll part`.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
local doll = world:addRagdoll({position = {0, 0}})
doll:body('lowerArmRight'):applyImpulse({300, 0})
```

### ragdoll:bodies()

Returns a table of every body of the figure, keyed by part name.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
local doll = world:addRagdoll()
for name, body in pairs(doll:bodies()) do
    body.data = {part = name}
end
```

### ragdoll:joint(part)

Returns the [`Joint2D`](#joint2d) that holds one part to the part above it, such as the shoulder for `upperArmLeft`, or `nil` for the `chest`, which holds the others. The parts are those of [`ragdoll:body`](#ragdollbodypart), and another name raises the same error.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
local doll = world:addRagdoll()
doll:joint('head').breakForce = 5000 -- A hard hit breaks this joint.
```

### ragdoll:joints()

Returns the list of the joints of the figure.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
local doll = world:addRagdoll()
print(#doll:joints()) -- 10
```

### ragdoll:destroy()

Removes the figure with its parts and joints.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
local doll = world:addRagdoll()
doll:destroy()
print(doll.valid) -- false
```

### Ragdoll2D properties

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `valid` | boolean | read | The value is `false` once a part was destroyed. |
| `mass` | number | read | The mass of the parts that are left, in kilograms. |

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
local doll = world:addRagdoll({height = 160, density = 2})
print(doll.mass, doll.valid)
```

## Vehicle2D

A `Vehicle2D`, named `haylen.Vehicle2D` in messages, is a car seen from the side. The function `world:addVehicle` makes one. The [guide](../2d/physics.md#vehicles-that-flip) explains why it does not flip. Two values of the same vehicle compare equal with `==`.

### world:addVehicle(options)

Builds a car and returns a `Vehicle2D`. It is a box chassis on two wheels, held by wheel joints on springy suspension along the vertical axis of the chassis. The motors size their torque from the mass of the car and the acceleration that the throttle asks for. So the car speeds up, brakes and coasts without lifting its nose or flipping. The center of mass sits at the height of the axles, the wheels spin as fast as they are driven, and an anti-roll coupling between the axles resists pitching. The throttle turns the car in the air.

The parts share a negative collision group, so the wheels never hit the chassis. The front of the car is its positive x side. The table `options` is optional, and an unknown key raises `Unknown option "<key>".`.

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `position` | Vec2 | `{0, 0}` | Center of the chassis. |
| `chassisWidth`, `chassisHeight` | number | `120`, `30` | Size of the chassis. |
| `wheelRadius` | number | `16` | Radius of both wheels. |
| `rearWheel`, `frontWheel` | Vec2 | `{-40, 20}`, `{40, 20}` | Wheel positions relative to the center of the chassis. |
| `density`, `wheelDensity`, `wheelFriction` | number | `2`, `1`, `0.9` | Materials of the chassis and the wheels. |
| `suspensionFrequency`, `suspensionDamping` | number | `5`, `0.7` | Stiffness of the springs in hertz and their damping ratio. |
| `suspensionTravel` | number | `10` | How far the wheels move up and down from where they start. |
| `acceleration` | number | `600` | Acceleration of full throttle in units per second squared. |
| `topSpeed` | number | `900` | Speed of the rims of the driven wheels at full throttle, in units per second. |
| `brakeAcceleration` | number | `1600` | Deceleration of the full brake in units per second squared. |
| `centerOfMass` | Vec2 | The height of the axles | Center of mass of the chassis, relative to its center. |
| `airControl` | number | `6` | Angular acceleration in radians per second squared that full throttle gives the chassis while no wheel touches the ground. |
| `antiRoll` | number | `0.5` | How much the springs of the two axles push against each other, from 0 to 1. It keeps the chassis level when it speeds up and slows down. |
| `drive` | string | `'rear'` | Driven wheels: `'rear'`, `'front'` or `'all'`. |
| `category`, `mask`, `group` | integer | `1`, all bits, `-2` | Collision filter of the parts, with a negative group. |
| `bullet` | boolean | `false` | Sweeps the chassis and the wheels against moving bodies too. |

Bad options raise `A vehicle needs a chassis and wheels with a size, a suspension travel of zero or more, a negative collision group, a positive acceleration, top speed and brake, air control of zero or more and an anti-roll from 0 to 1.`. These options are bad:

- A chassis or a wheel without size.
- A negative suspension travel.
- A group that is not negative.
- An acceleration, a top speed or a brake that is not positive.
- A negative air control.
- An anti-roll outside 0 to 1.

An unknown `drive` raises a bad argument error with `unknown value '<name>'`. An invalid material raises the error of the [body options](#worldaddbodyoptions), without leaving any part in the world.

```lua
local physics2d = require('haylen.physics2d')
local graphics2d = require('haylen.graphics2d')
local input = require('haylen.input')
local scene = require('haylen.scene')

local world, road, car, camera

scene.push({
    enter = function(self)
        world = physics2d.world(scene.world(self))
        road = world:addBody({type = 'static', shape = physics2d.newChain({{-2000, 300}, {0, 300}, {400, 220}, {800, 300}, {4000, 300}}), friction = 0.9})
        car = world:addVehicle({position = {0, 240}, drive = 'all', acceleration = 800, topSpeed = 1200})
        camera = graphics2d.newCamera()
    end,
    fixedUpdate = function(self, step)
        local ahead = input.keyDown('right') and 1 or 0
        local back = input.keyDown('left') and 1 or 0
        car.forward = ahead - back
        car.brake = input.keyDown('down') and 1 or 0
        world:step(step)
    end,
    render = function(self)
        camera.position = car.body.position
        graphics2d.beginWorld(camera)
        world:debugDraw()
        graphics2d.beginScreen()
        graphics2d.drawText(nil, string.format('Speed %.0f', car.speed), 40, 40, {size = 32})
    end,
})
```

### vehicle:joints()

Returns the two wheel joints, rear first.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
local vehicle = world:addVehicle()
for _, suspension in ipairs(vehicle:joints()) do
    suspension.spring = {frequency = 3, damping = 0.7}
end
```

### vehicle:destroy()

Removes the car with its chassis, wheels and joints.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
local vehicle = world:addVehicle()
vehicle:destroy()
print(vehicle.valid) -- false
```

### Vehicle2D properties

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `forward` | number | read and write | The throttle, from -1, full reverse, to 1, full ahead. At 0 the car rolls. Values outside are clamped. |
| `brake` | number | read and write | From 0 to 1, the share of the full brake that holds the wheels. Values outside are clamped. |
| `onGround` | boolean | read | Whether a wheel touched the ground in the last step. |
| `speed` | number | read | Speed of the chassis along its own axis in units per second, positive toward its front. |
| `body`, `rearWheel`, `frontWheel` | Body2D | read | The bodies of the car, `body` being the chassis. |
| `drive` | string | read | The driven wheels. |
| `valid` | boolean | read | The value is `false` once a part was destroyed. |

A parked car [sleeps](../2d/physics.md#sleeping) like any body. A `forward` or a `brake` that changes wakes it, and it stays awake while `forward` is not 0. A `forward`, `right` or `brake` that is not finite raises `The controls of a vehicle must be finite numbers.`. Every member except `valid` and `destroy` raises `The vehicle was destroyed.` once a part is gone.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
local vehicle = world:addVehicle({drive = 'front'})
vehicle.forward = 2
print(vehicle.forward, vehicle.drive, vehicle.onGround, vehicle.body.mass)
```

## TopDownVehicle2D

A `TopDownVehicle2D`, named `haylen.TopDownVehicle2D` in messages, is a car seen from above. The function `world:addTopDownVehicle` makes one. Two values of the same vehicle compare equal with `==`.

### world:addTopDownVehicle(options)

Builds a car and returns a `TopDownVehicle2D`. It is a box body with a front and a rear axle whose tires grip sideways up to a limit. So it steers, drifts when a turn asks for more grip than the tires have, skids on the hand brake, and slows down by rolling drag. It faces its positive x axis at rotation 0, and it suits a world without gravity.

Steering turns the front tires at a limited speed. The steering lock shrinks toward `highSpeedLock` of itself at the top speed, so the car stays easy to drive when it is fast. The table `options` is optional, and an unknown key raises `Unknown option "<key>".`.

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `position` | Vec2 | `{0, 0}` | Center of the car. |
| `rotation` | number | `0` | Heading in radians. |
| `length`, `width` | number | `80`, `40` | Size of the body along and across the car. |
| `density`, `friction`, `restitution` | number | `1`, `0.3`, `0.2` | Material of the body. |
| `frontAxle`, `rearAxle` | number | `26`, `-26` | Distances of the axles along the car from its center, front positive. |
| `acceleration`, `reverseAcceleration` | number | `700`, `350` | Accelerations of full throttle ahead and in reverse, in units per second squared. |
| `topSpeed`, `reverseSpeed` | number | `900`, `300` | Fastest speeds ahead and in reverse, in units per second. |
| `brakeAcceleration` | number | `1500` | Deceleration of the full brake in units per second squared. |
| `grip` | number | `1400` | Sideways acceleration the tires hold before they slide, in units per second squared. |
| `handBrakeGrip` | number | `0.25` | Share of the rear grip that the hand brake keeps. |
| `maxSteerAngle` | number | `0.6` | Largest angle of the front tires in radians, the steering lock. |
| `steeringSpeed` | number | `4` | How fast the front tires turn, in radians per second. |
| `highSpeedLock` | number | `0.4` | Share of the steering lock left at the top speed. |
| `rollingDrag` | number | `0.4` | Share of its speed that the car loses every second without throttle. |
| `angularDamping` | number | `2` | Angular damping of the body. |
| `drive` | string | `'rear'` | Driven axles: `'rear'`, `'front'` or `'all'`. |
| `category`, `mask`, `group` | integer | `1`, all bits, `0` | Collision filter of the body. |
| `bullet` | boolean | `false` | Sweeps the body against moving bodies too. |

Bad options raise `A top-down vehicle needs a size, a front axle ahead of the rear one, positive accelerations, speeds, brake, grip and steering speed, a steering lock and rolling drag of zero or more, and a hand brake grip and high speed lock from 0 to 1.`. These options are bad:

- A car without size.
- An acceleration, a speed, a brake, a grip or a steering speed that is not positive.
- A negative steering lock or rolling drag.
- A hand brake grip or a high speed lock outside 0 to 1.
- A front axle that is not ahead of the rear one.

An unknown `drive` raises a bad argument error with `unknown value '<name>'`. An invalid material raises the error of the [body options](#worldaddbodyoptions), without leaving the body in the world.

```lua
local physics2d = require('haylen.physics2d')
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')
local input = require('haylen.input')
local scene = require('haylen.scene')

local world, car, camera

scene.push({
    enter = function(self)
        world = physics2d.world(scene.world(self), {gravity = {0, 0}})
        car = world:addTopDownVehicle({position = {0, 0}, rotation = -math.pi / 2, grip = 1200})
        camera = graphics2d.newCamera()
    end,
    fixedUpdate = function(self, step)
        car.forward = (input.keyDown('up') and 1 or 0) - (input.keyDown('down') and 1 or 0)
        car.right = (input.keyDown('right') and 1 or 0) - (input.keyDown('left') and 1 or 0)
        car.handBrake = input.keyDown('space')
        world:step(step)
    end,
    render = function(self)
        local body = car.body
        camera.position = body.position
        graphics2d.beginWorld(camera)
        graphics2d.draw(graphics.whiteTexture(), body.x, body.y, {width = 80, height = 40, rotation = body.rotation, color = car.drifting and '#FFFFB040' or '#FF4080FF'})
    end,
})
```

### car:destroy()

Removes the car and its body.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld, {gravity = {0, 0}})
local car = world:addTopDownVehicle()
car:destroy()
print(car.valid) -- false
```

### TopDownVehicle2D properties

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `forward` | number | read and write | The throttle, from -1, full reverse, to 1, full ahead. Values outside are clamped. |
| `right` | number | read and write | The steering, from -1, full left as seen from the driver, to 1, full right. Values outside are clamped. |
| `brake` | number | read and write | From 0 to 1, the share of the full brake. Values outside are clamped. |
| `handBrake` | boolean | read and write | Whether the hand brake loosens the rear tires. |
| `steeringAngle` | number | read | The angle of the front tires, in radians. |
| `speed` | number | read | Speed along the car in units per second, positive forward. |
| `slip` | number | read | Sideways speed of the rear axle in units per second, which grows while the car drifts. |
| `drifting` | boolean | read | Whether a tire slid in the last step, because the turn asked for more grip than it has. |
| `body` | Body2D | read | The body of the car. |
| `valid` | boolean | read | The value is `false` once the body was destroyed. |

A parked car [sleeps](../2d/physics.md#sleeping) like any body, while its front tires still turn with `right`. A `forward` other than 0 wakes it and keeps it awake. A `forward`, `right` or `brake` that is not finite raises `The controls of a vehicle must be finite numbers.`. Every member except `valid` and `destroy` raises `The vehicle was destroyed.` once the body is gone.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld, {gravity = {0, 0}})
local car = world:addTopDownVehicle()
car.right = -0.5
car.handBrake = true
print(car.right, car.handBrake, car.speed, car.slip, car.drifting)
```

## Terrain2D

A `Terrain2D`, named `haylen.Terrain2D` in messages, is destructible ground. The function `world:addTerrain` makes one.

### world:addTerrain(options)

Creates a `Terrain`. The ground is stored as a grid of samples from 0, empty, to 1, solid. Bitmaps and polygons fill it, and shapes and explosions carve it. The solid areas become chain loops on one static body per chunk, traced with marching squares. The method `terrain:update()` rebuilds only the chunks that changed.

Marching squares places every point of an outline between two samples, as far along as the samples say the edge lies. Soft samples, such as the edges that `fill`, `carve` and `explode` blend, put the points where the shapes are. Hard samples of only 0 and 1, such as a mask of an image or a function that returns 0 or 1, put every point in the middle of the edge of a cell, so a gentle slope would trace as stairs. So the points between hard samples relax toward the curve through their neighbors, and each stays within half a cell of where it was traced, which is where the edge between such samples may lie. The points between soft samples stay where the samples put them. Slopes come out straight and bends come out round, in the drawing of the outlines and in their collision alike, so crates slide down a slope instead of bumping on steps. The points where an outline meets the edge of its chunk stay where they are, so neighboring chunks still meet.

Sample `(column, row)` lies at `{x, y} + {column, row} * cellSize`. So the terrain covers `(columns - 1) * cellSize` by `(rows - 1) * cellSize`. The terrain owns its bodies and starts empty. The table `options` is optional, and an unknown key raises `Unknown option "<key>".`.

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `columns`, `rows` | integer | `257`, `129` | Number of samples on each side. |
| `cellSize` | number | `4` | Distance between samples. |
| `position` | Vec2 | `{0, 0}` | Position of the first sample. |
| `chunkSize` | integer | `32` | Cells per chunk side. Smaller chunks rebuild faster after a small carve. |
| `simplifyTolerance` | number | `1` | How far the outlines may stray from the traced edge when they are simplified, in world units. |
| `density`, `friction`, `restitution`, `rollingResistance`, `tangentSpeed`, `oneWay` | number or Vec2 | as in [`world:addBody`](#worldaddbodyoptions) | Material of the ground, which every chunk body takes. |
| `category`, `mask`, `group` | integer | `1`, all bits, `0` | Collision filter of the ground. |

Fewer than 2 by 2 samples, a cell or chunk size that is not positive or a negative tolerance raise `A terrain needs at least 2 by 2 samples, a positive cell size and chunk size, and a tolerance of at least zero.`. A size, origin or tolerance that is not finite raises `The values of a terrain and of the shapes that fill or carve it must be finite numbers.`, and so does a circle or a point of a polygon that fills or carves it. More than 16777216 samples raise `A terrain holds at most 16777216 samples.`. An invalid material raises the error of the [body options](#worldaddbodyoptions).

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')
local m = require('haylen.math')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
local terrain = world:addTerrain({columns = 201, rows = 101, cellSize = 4})
local noise = m.noise2d(7)
terrain.samples = function(column, row)
    local surface = 200 + noise:fractal(column / 40, 0) * 60
    return row * 4 > surface and 1 or 0
end
print(terrain:update(), #terrain:bodies())
```

### terrain:sample(column, row)

Returns the sample at `column, row`, from 0 to 1. Each sample is stored in one byte, so a written value reads back rounded to the nearest of 256 levels. A sample outside the grid raises `The sample is outside the terrain.`.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
local terrain = world:addTerrain({columns = 3, rows = 2})
terrain.samples = {0, 0.5, 1, 1, 1, 1}
print(terrain:sample(1, 0)) -- 0.501960813999176
```

### terrain:fill(circle)

Adds material inside the circle `circle`, a `Circle2D` or a table `{center, radius}`, with soft edges, so outlines follow the shape between samples. The chunks the change reaches wait for the next `update`.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
local terrain = world:addTerrain({columns = 129, rows = 65, cellSize = 8})
terrain:fill({center = {512, 256}, radius = 80})
terrain:update()
```

### terrain:carve(circle)

Removes material inside the circle `circle`, with soft edges. The chunks the change reaches wait for the next `update`.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
local terrain = world:addTerrain({columns = 129, rows = 65, cellSize = 8})
terrain:fillPolygon({{0, 256}, {1024, 256}, {1024, 512}, {0, 512}})
terrain:carve({center = {300, 256}, radius = 40})
terrain:update()
```

### terrain:fillPolygon(points)

Adds material inside the polygon of `points`, a list of `Vec2` values or `{x, y}` tables, with soft edges. The chunks the change reaches wait for the next `update`.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
local terrain = world:addTerrain({columns = 129, rows = 65, cellSize = 8})
terrain:fillPolygon({{0, 300}, {500, 200}, {1024, 300}, {1024, 512}, {0, 512}})
terrain:update()
```

### terrain:carvePolygon(points)

Removes material inside the polygon of `points`, with soft edges. The chunks the change reaches wait for the next `update`.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
local terrain = world:addTerrain({columns = 129, rows = 65, cellSize = 8})
terrain:fillPolygon({{0, 256}, {1024, 256}, {1024, 512}, {0, 512}})
terrain:carvePolygon({{500, 250}, {560, 250}, {560, 330}, {500, 330}})
terrain:update()
```

### terrain:explode(circle, blast)

Carves a crater of the circle `circle` and applies a blast, then returns the hits of the blast, like [`world:explode`](#worldexplodeoptions). The optional table `blast` takes the options of `world:explode`. Its center defaults to the center of the crater, and its radius to twice the radius of the crater. A blast that is refused raises its error before anything is carved.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
local terrain = world:addTerrain({columns = 129, rows = 65, cellSize = 8})
terrain:fillPolygon({{0, 256}, {1024, 256}, {1024, 512}, {0, 512}})
terrain:update()
local hits = terrain:explode({center = {400, 256}, radius = 48}, {impulse = 900})
terrain:update()
print(#hits)
```

### terrain:update()

Rebuilds the collision of the chunks changed since the last update, and returns how many it rebuilt.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
local terrain = world:addTerrain({columns = 65, rows = 33, cellSize = 8})
terrain:fill({center = {256, 128}, radius = 60})
print(terrain.dirtyChunkCount, terrain:update(), terrain.dirtyChunkCount)
```

### terrain:isSolid(point)

Returns `true` when the point, a `Vec2` or `{x, y}`, lies inside the ground.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
local terrain = world:addTerrain({columns = 65, rows = 33, cellSize = 8})
terrain:fill({center = {256, 128}, radius = 60})
print(terrain:isSolid({256, 128}), terrain:isSolid({20, 20})) -- true false
```

### terrain:outlines()

Returns the collision outlines of every chunk as lists of `Vec2`, which also draw the ground. An outline wound the other way from the outline around it is a cave. Passed whole to [`graphics2d.drawPolygon`](graphics2d.md#graphics2ddrawpolygonpoints-color-order), the outlines fill as one shape, so the chunks join without a seam and the caves stay open.

```lua
local physics2d = require('haylen.physics2d')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local world, terrain, camera

scene.push({
    enter = function(self)
        world = physics2d.world(scene.world(self))
        terrain = world:addTerrain({columns = 65, rows = 33, cellSize = 8})
        terrain:fill({center = {256, 256}, radius = 120})
        terrain:update()
        camera = graphics2d.newCamera()
    end,
    render = function(self)
        graphics2d.beginWorld(camera)
        graphics2d.drawPolygon(terrain:outlines(), '#FF795548')
    end,
})
```

### terrain:bodies()

Returns the static bodies of the chunks that hold ground. A chunk keeps its body, with the `data` and the material that the app gave it, as long as it holds ground. A chunk that was carved empty and is filled again gets a new body.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
local terrain = world:addTerrain({columns = 65, rows = 33, cellSize = 8})
terrain:fill({center = {256, 128}, radius = 60})
terrain:update()
for _, body in ipairs(terrain:bodies()) do
    body.data = {ground = true}
end
```

### terrain:destroy()

Destroys the terrain with the bodies of its chunks. Destroying a terrain twice does nothing.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
local terrain = world:addTerrain({columns = 65, rows = 33, cellSize = 8})
terrain:destroy()
print(terrain.valid) -- false
```

### Terrain2D properties

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `columns`, `rows` | integer | read | Number of samples on each side. |
| `cellSize` | number | read | Distance between samples. |
| `samples` | list of numbers | read and write | Every sample, as [`terrain.samples`](#terrainsamples) describes. |
| `bounds` | Rect | read | The area the terrain covers. |
| `chunkCount` | integer | read | Number of chunks. |
| `dirtyChunkCount` | integer | read | Chunks that wait for `update`. |
| `valid` | boolean | read | The value is `false` once the terrain was destroyed. |

Every member except `valid` and `destroy` raises `The terrain was destroyed.` once the terrain is destroyed.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
local terrain = world:addTerrain({columns = 65, rows = 33, cellSize = 8, chunkSize = 16})
print(terrain.columns, terrain.rows, terrain.cellSize, terrain.bounds.width, terrain.chunkCount) -- 65 33 8.0 512.0 8
```

#### terrain.samples

Reading `samples` returns a new list of every sample from 0 to 1, stored row by row, which can shade the ground. Writing it replaces every sample. It takes a list of the same layout, like the alpha channel of an image, or a function of the column and row that returns each sample. A list of another length raises `The terrain needs one value per sample.`. The chunks that change wait for the next `update`.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
local terrain = world:addTerrain({columns = 3, rows = 2})
terrain.samples = {0, 0.5, 1, 1, 1, 1}
print(#terrain.samples) -- 6
```

## Fluid2D

A `Fluid2D`, named `haylen.Fluid2D` in messages, is a liquid of particles. The function `world:addFluid` makes one. The [guide](../2d/physics.md#liquids) explains how a fluid behaves and what it costs.

### world:addFluid(options)

Creates a `Fluid`. Its particles keep the density of particles half a smoothing radius apart, with the position based density constraints of particle fluids, so the liquid barely compresses under its own weight. They collide with the shapes of the world, and they push the dynamic bodies they hit, so crates float on the liquid or sink by their density.

The particles are not bodies. The fluid keeps them in flat arrays and moves them inside every `world:step()`, after the simulation advances the bodies, with its passes spread over the job system. Some rules follow from this:

- The particles collide with the solid shapes that pass their filter, and with chains from the side the chains collide on.
- Sensors, ray casts and queries never see the particles.
- Collisions follow the path of each particle over the step. So walls thinner than a particle hold it at its top speed and at any step length. A particle that touched a shape stays on the side it touched.
- The density passes move a particle at most 3 meters per second. So an impact squeezes the liquid for a moment instead of throwing it apart.
- A body takes the pushes of the particles only until it moves away from them as fast as they came at it. It also counts how far gravity moved it into them over the step. So a body far lighter than the liquid floats still instead of bouncing off it.
- A push that changes the speed of a sleeping body by less than 0.05 meters per second leaves it asleep. So crates that rest in still water fall asleep.

The table `options` is optional, and an unknown key raises `Unknown option "<key>".`.

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `radius` | number | `4` | Collision radius of the particles. |
| `smoothingRadius` | number | `16` | Distance within which particles interact. It also sets the spacing of `fluid:fill`, the density at which the liquid rests and the size of the metaballs that `fluid:draw` draws. |
| `density` | number | `1` | Kilograms per square meter of the area of a particle, which gives the particles the mass they push bodies with. |
| `friction` | number | `0.1` | How much particles that slide along shapes slow down, from 0 to 1. |
| `restitution` | number | `0` | How much particles bounce off shapes. |
| `viscosity` | number | `0.1` | How much the velocity of each particle blends toward those of its neighbors every step, from 0 to 1, which calms the motion within the liquid. |
| `iterations` | integer | `5` | Density passes in every step. More passes compress the liquid less and cost more. |
| `gravityScale` | number | `1` | Multiplies the world gravity for the particles. |
| `maxLinearSpeed` | number | `3000` | Speed limit of the particles in units per second. |
| `maxParticles` | integer | `8192` | The most particles the fluid holds, up to 1048576. A larger value raises `A fluid holds at most 1048576 particles.`. |
| `category`, `mask`, `group` | integer | `1`, all bits, `0` | The shapes the particles collide with, chosen like the shapes that would collide with a shape of this filter, as [collision filtering](#collision-filtering) describes. |

Bad options raise `A fluid needs a positive particle radius, a larger smoothing radius, from 1 to 64 iterations, a viscosity from 0 to 1, and a density, friction, restitution and top speed of zero or more.`. An option that is not finite, and a position, a velocity or an area of `fluid:spawn()` and `fluid:fill()` that is not, raises `The values of a fluid must be finite numbers.`. These options are bad:

- A radius that is not positive.
- A smoothing radius that is not larger than the radius.
- An iteration count outside 1 to 64.
- A viscosity outside 0 to 1.
- A negative density, friction, restitution or top speed.

```lua
local physics2d = require('haylen.physics2d')
local graphics = require('haylen.graphics')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local world, tank, water, crate, camera

scene.push({
    enter = function(self)
        world = physics2d.world(scene.world(self))
        -- Down the left wall, along the floor and up the right wall, so the walls hold the water inside.
        tank = world:addBody({type = 'static', shape = physics2d.newChain({{-300, -400}, {-300, 200}, {300, 200}, {300, -400}})})
        water = world:addFluid({radius = 4, smoothingRadius = 16, maxParticles = 3000})
        water:fill({-280, -200, 560, 200})
        crate = world:addBody({position = {0, -350}, shape = physics2d.newBox({60, 40}), density = 0.5})
        camera = graphics2d.newCamera()
    end,
    fixedUpdate = function(self, step)
        world:step(step)
    end,
    render = function(self)
        graphics2d.beginWorld(camera)
        water:draw({color = '#FF4FA3F7', outlineColor = '#FFB3E5FC', outlineWidth = 0.1, layer = 1})
        graphics2d.draw(graphics.whiteTexture(), crate.x, crate.y, {width = 60, height = 40, rotation = crate.rotation, color = '#FF8D6E63', layer = 2})
    end,
})
```

### fluid:spawn(position, velocity)

Adds a particle at `position` with the optional velocity `velocity`, zero by default. It returns `true`, or `false` when the fluid is full.

```lua
local physics2d = require('haylen.physics2d')
local scene = require('haylen.scene')

local world, basin, water

scene.push({
    enter = function(self)
        world = physics2d.world(scene.world(self))
        basin = world:addBody({type = 'static', shape = physics2d.newChain({{-200, -100}, {-200, 200}, {200, 200}, {200, -100}})})
        water = world:addFluid({maxParticles = 2000})
    end,
    fixedUpdate = function(self, step)
        water:spawn({math.random(-20, 20), -300}, {0, 150})
        world:step(step)
    end,
})
```

### fluid:fill(rect, velocity)

Fills a rectangle, a `Rect2D` or `{x, y, width, height}`, with particles half a smoothing radius apart. They are nudged off a perfect grid, so the pressure spreads them. The optional velocity `velocity` is zero by default. It returns how many particles it added before the fluid was full.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
local water = world:addFluid({maxParticles = 500})
print(water:fill({0, 0, 400, 400}, {0, 50})) -- 500
```

### fluid:remove(index)

Removes the particle at the position `index`, counted from 1, and moves the last particle into its place. A position below 1 raises a bad argument error with `particles count from 1`. A position past the last particle raises `The fluid has no such particle.`.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
local water = world:addFluid()
water:fill({0, 0, 80, 80})
water:remove(1)
print(water.count)
```

### fluid:clear()

Removes every particle.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
local water = world:addFluid()
water:fill({0, 0, 80, 80})
water:clear()
print(water.count) -- 0
```

### fluid:readPositions(buffer, first)

Writes the positions of the particles, two numbers per particle, `x` then `y`, and returns what it wrote into.

- A float buffer of [`haylen.collections`](collections.md#float-buffers) receives them from the position `first`, 1 by default. It must hold two values for each particle from there, or the call raises a bad argument error with `the buffer needs two values for each particle`.
- A list receives them from 1, and loses the entries after them.
- Without an argument, the method returns a new list.

Passing the same buffer or list every frame reads the fluid without allocating.

```lua
local physics2d = require('haylen.physics2d')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local world, water, positions, camera

scene.push({
    enter = function(self)
        world = physics2d.world(scene.world(self))
        water = world:addFluid()
        water:fill({0, 0, 80, 80})
        positions = {}
        camera = graphics2d.newCamera()
    end,
    fixedUpdate = function(self, step)
        world:step(step)
    end,
    render = function(self)
        graphics2d.beginWorld(camera)
        water:readPositions(positions)
        for index = 1, #positions, 2 do
            graphics2d.drawCircle(positions[index], positions[index + 1], water.radius, '#804FC3F7')
        end
    end,
})
```

### fluid:readVelocities(buffer, first)

Writes the velocities of the particles, two numbers per particle, like [`fluid:readPositions`](#fluidreadpositionsbuffer-first), and returns what it wrote into.

```lua
local collections = require('haylen.collections')
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
local water = world:addFluid()
water:fill({0, 0, 80, 80}, {30, 0})
local velocities = collections.newFloatBuffer(water.count * 2)
water:readVelocities(velocities)
print(velocities:get(1)) -- 30.0
```

### fluid:draw(options)

Draws the particles as metaballs on the current canvas, straight from the arrays of the fluid, without a table per particle. It works like [`graphics2d.drawMetaballs`](graphics2d.md#graphics2ddrawmetaballspoints-radius-options). An empty fluid draws nothing. The example of [`world:addFluid`](#worldaddfluidoptions) draws a fluid this way.

The optional table takes `radius`, the radius of each ball, which defaults to 0.6 smoothing radii. It also takes the `color`, `outlineColor`, `outlineWidth` and `threshold` of `drawMetaballs`, and the [draw order](graphics2d.md#draw-order) keys apart from `material`. An unknown key raises `Unknown option "<key>".`, and the values raise the errors of `drawMetaballs`.

```lua
local physics2d = require('haylen.physics2d')
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

local world, lava, camera

scene.push({
    enter = function(self)
        world = physics2d.world(scene.world(self))
        lava = world:addFluid({smoothingRadius = 20})
        lava:fill({0, 0, 200, 100})
        camera = graphics2d.newCamera()
    end,
    render = function(self)
        graphics2d.beginWorld(camera)
        lava:draw({radius = 14, color = '#FFFF7020', layer = 3})
    end,
})
```

### fluid:destroy()

Destroys the fluid with its particles. Destroying a fluid twice does nothing.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
local water = world:addFluid({radius = 5})
water:destroy()
print(water.valid) -- false
```

### Fluid2D properties

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `count` | integer | read | Number of particles. |
| `radius` | number | read | Radius of the particles. |
| `stepTime` | number | read | Seconds that the fluid took in the last step. The [guide](../2d/physics.md#the-physics-benchmark) lists what fluids of several sizes cost. |
| `valid` | boolean | read | The value is `false` once the fluid was destroyed. |

Every member except `valid` and `destroy` raises `The fluid was destroyed.` once the fluid is destroyed.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
local water = world:addFluid({radius = 5})
water:fill({0, 0, 80, 80})
world:step(1 / 60)
print(water.count, water.radius, water.stepTime)
```

## Grabber2D

A `Grabber2D`, named `haylen.Grabber2D` in messages, drags dynamic bodies with a mouse, a finger or a cursor. The function `world:addGrabber` makes one. The [guide](../2d/physics.md#dragging-bodies-with-a-mouse-or-a-finger) explains why it pulls better than a target joint alone.

### world:addGrabber(options)

Creates a `Grabber2D`. It takes the body nearest to a point within its pick radius, holds it by the point it took, and pulls that point toward a target with a soft spring. The force of the spring grows with everything joined to the body. So one hand of a ragdoll drags the whole figure, and a heavy chain follows as well as a pebble. A point outside the shapes takes the body by the nearest point of its shape, so the pull never jumps. The grabber never takes sensors, static bodies or kinematic bodies. It holds the body with a target joint to the world. The table `options` is optional, and an unknown key raises `Unknown option "<key>".`.

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `pickRadius` | number | `0` | Distance in world units around the point within which bodies are taken. |
| `strength` | number | `30` | The pull, as a multiple of the weight under standard gravity, [`m.standardGravity`](math.md#mstandardgravity), of the held body and every dynamic body joined to it, directly or through others. |
| `spring` | table | `{frequency = 5, damping = 0.7}` | The spring that pulls, with its frequency in hertz and the ratio of its damping, where 1 stops without a swing. A key that the table lacks keeps its default. |
| `mask` | integer or list | every category | The categories of the bodies the grabber takes, as in a [query filter](#query-filters). Another value raises `The option "mask" of a grabber takes the names of categories or whole numbers of 32 bits.`. |

A pick radius that is negative or not finite raises `A grabber needs a finite pick radius of zero or more.`. A strength, frequency or damping that is not positive raises `A grabber needs a positive "strength", and a "spring" with a positive "frequency" and "damping".`. Both happen at creation and when the properties change.

```lua
local physics2d = require('haylen.physics2d')
local graphics2d = require('haylen.graphics2d')
local input = require('haylen.input')
local scene = require('haylen.scene')

local world, ground, crate, doll, hand, camera

scene.push({
    enter = function(self)
        world = physics2d.world(scene.world(self))
        ground = world:addBody({type = 'static', position = {0, 300}, shape = physics2d.newBox({1600, 40})})
        crate = world:addBody({position = {-200, 200}, shape = physics2d.newBox({48, 48})})
        doll = world:addRagdoll({position = {200, 200}})
        hand = world:addGrabber({pickRadius = 24})
        camera = graphics2d.newCamera()
    end,
    update = function(self, dt)
        local x, y = camera:screenToWorld(input.mousePosition())
        if input.mousePressed() then
            hand:grab({x, y})
        elseif input.mouseReleased() then
            hand:release()
        end
        hand:moveTo({x, y})
    end,
    fixedUpdate = function(self, step)
        world:step(step)
    end,
    render = function(self)
        graphics2d.beginWorld(camera)
        world:debugDraw()
        if hand.holding then
            graphics2d.drawLine(hand.handle.x, hand.handle.y, hand.target.x, hand.target.y, 2, '#FFFFE080')
        end
    end,
})
```

### grabber:grab(point)

Takes the dynamic body nearest to the world point `point`, releasing the body it held, and returns it. It returns `nil` when no dynamic body is within the pick radius. A point that is not finite raises an error and leaves the held body in the hand.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
local crate = world:addBody({position = {0, 0}, shape = physics2d.newBox({48, 48})})
local grabber = world:addGrabber({pickRadius = 16})
print(grabber:grab({30, 0}) == crate) -- true
```

### grabber:moveTo(target)

Moves the target that the held point is pulled toward to the world point `target`. A target that is not finite raises `A grabber needs a finite target.` and keeps the one before.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
local crate = world:addBody({position = {0, 0}, shape = physics2d.newBox({48, 48})})
local grabber = world:addGrabber()
grabber:grab({0, 0})
grabber:moveTo({200, -100})
print(grabber.target.x, grabber.target.y) -- 200.0 -100.0
```

### grabber:release()

Lets the held body go.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
local crate = world:addBody({position = {0, 0}, shape = physics2d.newBox({48, 48})})
local grabber = world:addGrabber()
grabber:grab({0, 0})
grabber:release()
print(grabber.holding, grabber.force) -- false 0.0
```

### grabber:destroy()

Lets go of the held body and destroys the grabber. Destroying a grabber twice does nothing.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
local grabber = world:addGrabber()
grabber:destroy()
print(grabber.valid) -- false
```

### Grabber2D properties

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `holding` | boolean | read | Whether the grabber holds a body. |
| `body` | Body2D or nil | read | The body it holds. |
| `target` | Vec2 | read | The target of the pull. |
| `handle` | Vec2 | read | Where the held point of the body is, which draws the line of the drag. It is the target while nothing is held. |
| `force` | number | read | The most force of the pull in world units, which `grab` sized for the bodies joined to the held one. It is 0 while nothing is held. |
| `pickRadius`, `strength` | number | read and write | The options. A change also applies to a body already held. |
| `spring` | table | read and write | The spring of the options, `{frequency, damping}`. A read returns a copy, a table that lacks a key keeps the value of the grabber, and a change also applies to a body already held. |
| `valid` | boolean | read | The value is `false` once the grabber was destroyed. |

Every member except `valid` and `destroy` raises `The grabber was destroyed.` once the grabber is destroyed.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
local grabber = world:addGrabber()
grabber.pickRadius = 32
grabber.strength = 60
print(grabber.holding, grabber.body, grabber.handle.x, grabber.spring.frequency)
```

## ForceField2D

A `ForceField2D`, named `haylen.ForceField2D` in messages, is an area of the world that pushes the dynamic bodies inside it. The function `world:addForceField` makes one. The [guide](../2d/physics.md#wind-magnets-planets-and-water) explains each kind of field.

### world:addForceField(options)

Creates a `ForceField2D`. It pushes the bodies inside it every step, before the simulation advances them, in C++ without a call per body.

- A `'radial'` field pulls toward its center, like a magnet, an attractor or the gravity of a planet. A negative strength pushes away.
- A `'directional'` field pushes one way, like wind or a jet of air.
- A `'vortex'` field swirls, clockwise on screen with a positive strength.
- A `'wind'` field is air that blows along its `direction` at the speed `strength`, in units per second. It pushes each circle, capsule and polygon whose middle lies in the area, by the size the shape shows the wind and by the square of the speed at which the air passes it. A body that moves with the wind feels less of it, so light bodies drift at about the speed of the wind and heavy ones barely move, and `lift` makes tilted plates and leaves sail across the wind. A step applies the push of the wind as one force, so a shape that is light for the area it shows the wind can pass the speed of the wind within one step and shake. A shape stays steady while its density times its thickness along the wind in meters is above 0.6 times the speed of the wind in meters per second times the length of a step. A plate 6 units thick of density 2.5 meets that in a wind of 700 units per second at 60 steps per second.
- A `'buoyancy'` field is water. It floats each shape by the area it has under the surface, at the center of that area, with the weight of the water it displaces. It also drags the shape toward the flow. So bodies lighter than the water float, and heavier ones sink.

Radial, directional and vortex fields push a body whose center of mass lies in the area. Applying a field never wakes a body, so floating and resting bodies fall asleep. Changing the field wakes the bodies in it, and moving it also wakes the bodies that it leaves, while a property set to the value it has wakes nothing. The table `options` is required, and an unknown key raises `Unknown option "<key>".`.

The area is a circle of `radius` around the position when the radius is positive. Otherwise, it is a rectangle of `size`, centered on the position, when both of its sides are positive. Otherwise, it is the polygon of `points` around the position. A buoyancy field needs a rectangle or a convex polygon, whose top is the surface of the water.

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `kind` | string | `'radial'` | One of `'radial'`, `'directional'`, `'vortex'`, `'buoyancy'` or `'wind'`. |
| `position` | Vec2 | `{0, 0}` | Position of the field. |
| `radius` | number | `0` | Radius of a circular area. |
| `size` | Vec2 | `{0, 0}` | Size of a rectangular area. |
| `points` | list of Vec2 | none | Corners of a polygonal area, relative to the position. |
| `strength` | number | `0` | Acceleration in units per second squared, the same for every body. When `acceleration` is `false`, it is a force in world units. A wind field takes it as the speed of its air in units per second. |
| `direction` | Vec2 | `{1, 0}` | Direction of a directional or wind field. |
| `falloff` | string | `'none'` | How the strength fades with the distance from the position. With `'linear'` it falls to zero at the radius, or at half the larger side of other areas. With `'inverseSquare'` it is multiplied by the square of `minDistance` over the squared distance, like gravity. |
| `minDistance` | number | `0` | Distance within which an inverse square field keeps its full strength, such as the surface of a planet. |
| `acceleration` | boolean | `true` | Treats `strength` as an acceleration. A field of forces pushes light bodies further than heavy ones. |
| `density` | number | `1` | Density of the water of a buoyancy field, in kilograms per square meter. |
| `linearDrag` | number | `0` | Share of their speed relative to the flow that bodies lose every second. |
| `angularDrag` | number | `0` | Share of their spin that bodies lose every second. |
| `airDrag` | number | `1` | Share of the speed of a body that the air of a wind field resists. At 1 a body that moves as fast as the wind feels none of it, and at 0 the wind pushes a moving body as hard as a still one. |
| `lift` | number | `0` | Share of the push of a wind field that turns across the wind, which makes plates and leaves sail. |
| `flow` | Vec2 | `{0, 0}` | Velocity that the drag pulls bodies toward, such as a current or the wind of a drag field. |
| `exclusions` | list | none | Rectangles that the field never reaches, tables `{body, position, rotation, size}`, such as the hold of a boat below the water line or a shelter from the wind, so the field leaves alone a body whose center of mass lies inside. A rectangle with a `body` moves with it in its space, and never shields that body itself. |
| `category`, `mask`, `group` | integer | `1`, all bits, `0` | The bodies the field pushes, chosen like the shapes that would collide with a shape of this filter, as [collision filtering](#collision-filtering) describes. |
| `enabled` | boolean | `true` | Whether the field pushes. |

Bad options raise `A force field needs a circle, a rectangle or a polygon of at least three points, convex for buoyancy, a direction that is not zero, drags, a density and a minimum distance of zero or more, and a minimum distance for an inverse square falloff.`. These options are bad:

- An area without size.
- A polygon of fewer than three points.
- A buoyancy area that is not convex.
- A zero direction.
- A negative drag, density or minimum distance.
- An inverse square falloff without a minimum distance.

A number that is not finite raises `The values of a force field must be finite numbers.`.

An exclusion without a `size` on both axes raises `An exclusion of a force field needs a size above zero on both axes.`, and one whose `body` is destroyed or of another world raises `An exclusion of a force field moves with a live body of its own world.`.

An unknown kind or falloff raises a bad argument error with `unknown value '<name>'`.

```lua
local physics2d = require('haylen.physics2d')
local input = require('haylen.input')
local scene = require('haylen.scene')

local kMetal = 2
local world, floor, pool, fan, magnet

scene.push({
    enter = function(self)
        world = physics2d.world(scene.world(self))
        floor = world:addBody({type = 'static', position = {0, 520}, shape = physics2d.newBox({2400, 40})})

        pool = world:addForceField({kind = 'buoyancy', position = {400, 350}, size = {600, 300}, density = 1.2, linearDrag = 1, angularDrag = 1, flow = {40, 0}})
        fan = world:addForceField({kind = 'directional', position = {-400, 200}, size = {200, 600}, strength = 1500, direction = {0, -1}})
        magnet = world:addForceField({kind = 'radial', position = {-800, 0}, radius = 300, strength = 2000, falloff = 'linear', mask = kMetal})

        for index = 1, 6 do
            local crate = world:addBody({position = {-900 + index * 220, -200}, shape = physics2d.newBox({40, 40}), density = index % 2 == 0 and 0.5 or 2, category = index % 3 == 0 and kMetal or 1})
        end
    end,
    update = function(self, dt)
        if input.keyPressed('f') then
            fan.enabled = not fan.enabled
        end
        if input.keyPressed('m') then
            magnet.strength = -magnet.strength
        end
    end,
    fixedUpdate = function(self, step)
        world:step(step)
    end,
})
```

The hold of a boat stays dry through an exclusion that moves with the boat, so the cargo rests on its floor instead of floating on water that is not there.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local world = physics2d.world(nodes.newWorld())
local hull = physics2d.newCompound({
    {shape = physics2d.newBox({200, 10}), position = {0, 40}},
    {shape = physics2d.newBox({10, 80}), position = {-95, 0}},
    {shape = physics2d.newBox({10, 80}), position = {95, 0}},
})
local boat = world:addBody({position = {0, 0}, shape = hull, density = 0.8})
local cargo = world:addBody({position = {0, 20}, shape = physics2d.newBox({20, 20}), density = 0.2})
local sea = world:addForceField({kind = 'buoyancy', position = {0, 300}, size = {2000, 600}, linearDrag = 1, exclusions = {{body = boat, size = {180, 80}}}})
print(#sea.exclusions) -- 1
```

A planet is a radial field with an inverse square falloff whose minimum distance is its radius, in a world without gravity. A body launched at the speed `math.sqrt(strength * minDistance ^ 2 / distance)` orbits it in a circle.

```lua
local physics2d = require('haylen.physics2d')
local scene = require('haylen.scene')

local world, surface, gravity, planet, ground, orbit, moon

scene.push({
    enter = function(self)
        world = physics2d.world(scene.world(self), {gravity = {0, 0}, subSteps = 8})
        surface, gravity = 100, 800
        planet = world:addForceField({kind = 'radial', radius = 2000, strength = gravity, falloff = 'inverseSquare', minDistance = surface})
        ground = world:addBody({type = 'static', shape = physics2d.newCircle(surface)})

        orbit = 300
        moon = world:addBody({position = {orbit, 0}, linearVelocity = {0, math.sqrt(gravity * surface * surface / orbit)}, shape = physics2d.newCircle(8)})
    end,
    fixedUpdate = function(self, step)
        world:step(step)
    end,
})
```

### field:destroy()

Stops the field for good and wakes the bodies inside it, so what floated in it falls.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
local field = world:addForceField({kind = 'vortex', radius = 200, strength = 300})
field:destroy()
print(field.valid) -- false
```

### ForceField2D properties

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `kind` | string | read | The kind of the field. |
| `enabled` | boolean | read and write | Whether the field pushes. |
| `strength` | number | read and write | The strength of the field. |
| `position` | Vec2 | read and write | The position of the field, which moves its area. |
| `direction` | Vec2 | read and write | The direction of a directional or wind field. |
| `flow` | Vec2 | read and write | The velocity the drag pulls toward. |
| `density` | number | read and write | The density of the water. |
| `linearDrag`, `angularDrag` | number | read and write | The drags of the field. |
| `airDrag`, `lift` | number | read and write | The drag and the lift of the air of a wind field. |
| `exclusions` | list | read and write | The rectangles that the field never reaches, a new list of the tables of the option, without those whose body was destroyed. Writing takes a whole list, so a change of one rectangle writes the list back. |
| `bounds` | Rect | read | The bounds of the area. |
| `bodyCount` | integer | read | The bodies the field pushed in the last step. |
| `valid` | boolean | read | The value is `false` once the field was destroyed. |

These errors can happen:

- A zero direction raises `A force field needs a direction that is not zero.`.
- A negative density raises `A force field needs a density of zero or more.`.
- A negative drag raises `A force field needs drags of zero or more.`.
- A value that is not finite raises `The values of a force field must be finite numbers.`.
- Every member except `valid` and `destroy` raises `The force field was destroyed.` once the field is destroyed.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
local field = world:addForceField({kind = 'directional', size = {400, 400}, strength = 600})
field.direction = {0, -1}
field.position = {100, 0}
field.linearDrag = 0.5
print(field.kind, field.bounds.width, field.bodyCount, field.enabled)
```

## Sight2D

A `Sight2D`, named `haylen.Sight2D` in messages, is an eye on a body that sees the bodies within a cone after every step: within `range` world units of the eye, within `angle` radians around the direction it looks and with a clear line from the eye to the middle of their bounds. It sees the bodies with a shape whose category shares a bit with its `mask`, and a body in view stays in view until it passes `loseRange`. Each body in view is a stimulus of sight in its perception, with the category of its shape as its team. It works until its `destroy`, or until its body or its world ends, whether or not the app holds it. Every member but `valid` and `destroy` raises `The 2D sense was destroyed.` once it is destroyed.

### body:addSight(options)

Gives the body a sight and returns it. The table `options` is optional, and an unknown key raises `Unknown option "<key>".`.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `perception` | Perception | a new one | The [perception](ai.md#perception) it publishes into. |
| `angle` | number | `2.0944` | The whole angle of the cone in radians, above 0 and at most two pi. |
| `range` | number | `300` | How far it sees, in world units. |
| `loseRange` | number | the range | How far a body in view goes before the sight loses it, at least the range. |
| `eye` | Vec2 | `{0, 0}` | Where the eye sits, in the space of the body. |
| `forward` | Vec2 | `{1, 0}` | Where the eye looks, in the space of the body. |
| `mask` | integer | every category | The categories of the bodies it sees. |
| `occluders` | integer | every category | The categories of the shapes that block its lines. |
| `enabled` | boolean | `true` | Whether it looks. One whose body is not enabled sees nothing until the body is enabled again. |

An angle out of range raises `The angle of a 2D sight must be a number of radians above 0 and at most two pi.`, a range of zero or less raises `The range of a 2D sight must be a finite number of world units above zero.`, a lose range below the range raises `The lose range of a 2D sight must be a finite number of world units at or above its range.`, and a forward of zero raises `The forward direction of a 2D sight must be a vector of finite numbers that is not zero.`.

```lua
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld, {gravity = {0, 0}})
local guard = world:addBody({type = 'kinematic', position = {300, 200}, rotation = math.pi, shape = physics2d.newBox({24, 24})})
local eyes = guard:addSight({angle = math.rad(90), range = 260, mask = 2, occluders = 1})
eyes.perception:on('lost', function(record)
    print('Lost the thief near ' .. tostring(record.position))
end)
```

### sight:debugDraw(order)

Draws the cone as the eye stands now, its edges and the arc of its range, and a line from the eye to each body in view on the current canvas. The lines keep the same width on the screen at any zoom. The optional table `order` takes the `layer`, `depth` and `blend` fields of [`haylen.graphics2d`](graphics2d.md).

```lua
local graphics2d = require('haylen.graphics2d')
local scene = require('haylen.scene')

scene.push({
    render = function(self)
        graphics2d.beginScreen()
        eyes:debugDraw({layer = 20})
    end,
})
```

### sight:destroy()

Stops the sight at once. Destroying a destroyed sight does nothing.

### Sight2D properties

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `visible` | list | read | The bodies in view after the last step. |
| `perception` | Perception | read | The perception it publishes into. |
| `angle`, `range`, `loseRange`, `eye`, `forward`, `mask`, `occluders` and `enabled` | | read and write | The options of the same names. |
| `valid` | boolean | read | Whether the sight lives. |

## Hearing2D

A `Hearing2D`, named `haylen.Hearing2D` in messages, is an ear on a body that hears the noises of [`world:reportNoise`](#worldreportnoiseposition-options) after every step: the noises within `range` world units of the ear and within their own range, whose team shares a bit with its `mask`. With `occlusion` above zero, a noise whose line to the ear crosses a shape of `occluders`, other than the shapes of the bodies of the noise and of the ear, loses that share of its strength. It works until its `destroy`, or until its body or its world ends, whether or not the app holds it. Every member but `valid` and `destroy` raises `The 2D sense was destroyed.` once it is destroyed.

### body:addHearing(options)

Gives the body a hearing and returns it. The table `options` is optional, and an unknown key raises `Unknown option "<key>".`.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `perception` | Perception | a new one | The [perception](ai.md#perception) it publishes into. |
| `range` | number | `500` | How far it hears, in world units. |
| `ear` | Vec2 | `{0, 0}` | Where the ear sits, in the space of the body. |
| `mask` | integer | every category | The teams of the noises it hears. |
| `occlusion` | number | `0` | The share of its strength that a noise loses behind a wall, from 0 to 1. |
| `occluders` | integer | every category | The categories of the shapes that muffle noises. |
| `enabled` | boolean | `true` | Whether it listens. One whose body is not enabled hears nothing until the body is enabled again. |

A range of zero or less raises `The range of a 2D hearing must be a finite number of world units above zero.`, and an occlusion out of 0 to 1 raises `The occlusion of a 2D hearing must be a number from 0 to 1.`.

```lua
local ears = guard:addHearing({perception = eyes.perception, range = 400, occlusion = 0.5})
```

### hearing:destroy()

Stops the hearing at once. Destroying a destroyed hearing does nothing.

### Hearing2D properties

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `perception` | Perception | read | The perception it publishes into. |
| `range`, `ear`, `mask`, `occlusion`, `occluders` and `enabled` | | read and write | The options of the same names. |
| `valid` | boolean | read | Whether the hearing lives. |

## SoundOcclusion2D

A `SoundOcclusion2D`, named `haylen.SoundOcclusion2D` in messages, sets the [occlusion](audio.md#voiceocclusion) of the voices of `haylen.audio` from the bodies of its world, in C++ after every step. The function `world:addSoundOcclusion` makes one. For each voice it follows, it casts five rays in one batch from the listener: one to the voice and four to points across the line to it, up to `spread` world units to each side. The share of the rays that hit a body moves toward its new value over about `smoothing` seconds, and the occlusion of the voice becomes that share times `direct` and times `reverb`. A voice that ends leaves on its own, and a voice that leaves, or that the occlusion follows when it is destroyed, hears no obstacle again. Its world keeps it until it is destroyed or the world ends. Every member but `valid` and `destroy` raises `The 2D sound occlusion was destroyed.` once it or its world is gone. The [spatial audio guide](../audio/spatial.md#occlusion-from-physics) shows where it fits.

### world:addSoundOcclusion(options)

Makes an occlusion of the world for the mixer of the app. The table `options` is optional, and an unknown key raises `Unknown option "<key>".`.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `direct` | number | `1` | The direct occlusion of a voice that every ray finds blocked, from `0` to `1`. |
| `reverb` | number | `0.5` | The reverb occlusion of a voice that every ray finds blocked, from `0` to `1`. |
| `spread` | number | `16` | How far to each side of the voice the outermost rays aim, in world units. |
| `smoothing` | number | `0.1` | About how many seconds a change of the blocked share takes, or `0` to follow each step at once. |
| `mask`, `sensors` and `ignore` | | | The bodies that the rays hit, as the [filter of the queries](#query-filters) takes them, such as the body of the player and the bodies that make the sounds in `ignore`. |

A `direct` or `reverb` out of range raises `A 2D sound occlusion needs a "direct" and a "reverb" from 0 to 1.`, a negative `spread` raises `A 2D sound occlusion needs a "spread" of 0 world units or more.`, and a negative `smoothing` raises `A 2D sound occlusion needs a "smoothing" of 0 seconds or more.`.

```lua
local assets = require('haylen.assets')
local audio = require('haylen.audio')

local occlusion = world:addSoundOcclusion({direct = 0.9, reverb = 0.4, smoothing = 0.15, ignore = {player}})
local generator = audio.play(assets.load('sfx/generator.ogg'), {loop = true, x = 600, y = 40})
occlusion:add(generator)
```

### occlusion:add(voice)

Follows a voice that plays in the plane of a 2D scene. Following a voice twice does nothing. Another voice raises `A 2D sound occlusion follows only a voice that plays in the plane of a 2D scene. Place the voice with "x" and "y" instead of a "position".`.

```lua
occlusion:add(audio.play(assets.load('sfx/drip.ogg'), {loop = true, x = -200, y = 60}))
```

### occlusion:remove(voice)

Stops following the voice, which hears no obstacle again.

```lua
occlusion:remove(generator)
```

### occlusion:has(voice)

Returns whether the occlusion follows the voice.

```lua
print(occlusion:has(generator))
```

### occlusion:blocked(voice)

Returns the smoothed share of the rays of the voice that a body blocks, from `0` to `1`, or `0` for a voice that the occlusion does not follow.

```lua
print(occlusion:blocked(generator))
```

### occlusion:destroy()

Stops the occlusion at once and lets every voice it followed sound unoccluded. Destroying a destroyed occlusion does nothing.

```lua
occlusion:destroy()
```

### SoundOcclusion2D properties

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `count` | integer | read | The voices that it follows. |
| `direct`, `reverb`, `spread` and `smoothing` | number | read and write | The options of the same names. |
| `mask`, `sensors` and `ignore` | | read and write | The filter of the rays. |
| `valid` | boolean | read | Whether the occlusion and its world live. |

## TileCollision2D

A `TileCollision2D`, named `haylen.TileCollision2D` in messages, holds the static bodies of the collision of a [`Map2D`](tiled.md#map2d) of `haylen.tiled` in a world. On orthogonal maps the solid shapes of touching tiles merge into chain loops, so bodies slide along them without catching. Tiled shapes can also become sensors and [one-way platforms](#one-way-platforms). The [Tiled guide](../2d/tiled.md#collision) explains how the collision of a map works.

### world:addTileCollision(map, options)

Adds the collision of the map `map` to the world and returns a `TileCollision2D`. It makes one body for each tile layer whose `collision` property is not `false`, even when the layer has no collision shapes yet, so the tiles that `map:setTile` places later collide on it. It makes one body for each object layer with collision objects. The visibility of a layer does not matter. A loaded map asset is no map, so make one with [`tiled.newMap`](tiled.md#tilednewmapasset) first.

- **Tile layers** add the collision shapes of their tiles, placed and flipped with each tile. A tileset that draws its tiles at the size of the grid scales their shapes with them. A tile layer whose `collision` property is `false` adds nothing and gets no body.
- **Merging**: On orthogonal maps, the solid closed shapes of touching tiles merge into chain loops around each solid region, solid from the outside, with loops around the holes inside it. A region whose outline has only three corners, such as a lone triangle, stays a polygon. Sensors, polylines and shapes whose `oneWay` property is `true` stay separate children of the body. Isometric, staggered, hexagonal and oblique maps keep one child for each tile shape. The shape of each body is a compound, so a [hit](#hit-tables) or a [contact](#contact-tables) names the child it met.
- **Object layers** whose class is `collision` add every object. Other object layers add only the objects whose class is `collision`. Points and text objects add nothing, polylines become segments, and ellipses and capsules become polygons. Tile objects cover their image where it draws, placed by the object alignment of their tileset.
- **Sensors and platforms**: Objects and tile shapes whose `sensor` property is `true` become sensors. Those whose `oneWay` property is `true` become [one-way platforms](#one-way-platforms) that only block bodies from above, on tile layers and object layers alike.
- **Filters**: The layer properties `category` and `mask` set the collision filter of the shapes of a layer, as whole numbers of 32 bits. The category is 1 by default and the mask is every bit. Other values raise `The collision property "<name>" of the Tiled layer "<layer>" needs a whole number of 32 bits, from 0 to 4294967295.`.

Before each step of the world, the collision catches up with the [revisions](tiled.md#revisions) of the map: an edit of cells traces the blocks of 32 by 32 cells around them again, and a layer that joins or leaves the map gains or loses its body. Chain loops have no inside. So point queries such as `world:queryPoint` find nothing inside a solid region of a tile layer, ray casts hit its outline only from outside, and shape casts hit its outline from both sides.

The table `options` is optional. Its only key, `owner`, a table or a userdata such as a scene, ends the collision when the owner ends, as the [owners of `haylen.events`](events.md#owners) describe. Without an `owner`, the collision takes the default owner. The world keeps the collision until its owner ends, until its `destroy` or until the world ends. An unknown key raises `Unknown option "<key>".`.

```lua
local assets = require('haylen.assets')
local graphics2d = require('haylen.graphics2d')
local input = require('haylen.input')
local physics2d = require('haylen.physics2d')
local scene = require('haylen.scene')
local tiled = require('haylen.tiled')

local world, map, renderer, camera

scene.push({
    load = function(self)
        world = physics2d.world(scene.world(self))
        map = tiled.newMap(assets.load('maps/level.tmj'))
        renderer = graphics2d.newTileMapRenderer(map)
        camera = graphics2d.newCamera()

        self.walls = world:addTileCollision(map, {owner = self})
        local bodies = self.walls:bodies()
        print(#bodies, bodies[1].type)
    end,
    update = function(self, dt)
        if input.mousePressed() then
            -- Digging a tile out of the ground traces the collision around it again before the next step.
            local column, row = map:worldToCell(camera:screenToWorld(input.mousePosition()))
            map:setTile('ground', column, row, 0)
        end
    end,
    fixedUpdate = function(self, step)
        world:step(step)
    end,
    render = function(self)
        graphics2d.beginWorld(camera)
        renderer:draw(camera)
        world:debugDraw()
    end,
})
```

### Properties

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `valid` | boolean | read | The value is `false` once the collision ended. |

### collision:bodies()

Returns the bodies of the collision in map order, as `Body2D` handles. The body of a tile layer stays while the layer does, even without children, so an edit of the map keeps the same bodies. A body that the app destroys leaves the list and takes the collision of its layer along, which no later edit of the map brings back.

```lua
local assets = require('haylen.assets')
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')
local tiled = require('haylen.tiled')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
local walls = world:addTileCollision(tiled.newMap(assets.load('maps/level.tmj')))
for _, body in ipairs(walls:bodies()) do
    body.data = {wall = true}
end
```

### collision:update()

Catches up with the edits of the map at once, which the world also does before each step, such as before the outlines of this frame must show the tile that the app just placed.

```lua
local assets = require('haylen.assets')
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')
local tiled = require('haylen.tiled')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
local map = tiled.newMap(assets.load('maps/level.tmj'))
local walls = world:addTileCollision(map)
map:setTile('ground', 3, 4, 1)
walls:update()
print(#walls:bodies()[1]:outlines())
```

### collision:destroy()

Destroys the bodies of the collision and stops following the map. A collision that ended does nothing.

```lua
local assets = require('haylen.assets')
local nodes = require('haylen.nodes')
local physics2d = require('haylen.physics2d')
local tiled = require('haylen.tiled')

local nodesWorld = nodes.newWorld()
local world = physics2d.world(nodesWorld)
local walls = world:addTileCollision(tiled.newMap(assets.load('maps/level.tmj')))
walls:destroy()
print(walls.valid, world.bodyCount) -- false 0
```

## Errors

Invalid input raises Lua errors with these messages.

| Message | Cause |
| --- | --- |
| `The events of a body need a component of the type "body2d".` | Raised by `physics2d.bodyEvents`, as its section explains. |
| `The ignored pair <n> of the contact rules of a 2D physics world needs a category on each side.` | A table written to `world.contactRules` breaks the rule that [contact rules](#contact-rules) describe. |
| `The ignored groups <n> of the contact rules of a 2D physics world need a group other than 0 on each side.` | A table written to `world.contactRules` breaks the rule that [contact rules](#contact-rules) describe. |
| `The material <n> of the contact rules of a 2D physics world needs a category on each side.` | A table written to `world.contactRules` breaks the rule that [contact rules](#contact-rules) describe. |
| `The material <n> of the contact rules of a 2D physics world gives neither a friction nor a restitution.` | A table written to `world.contactRules` breaks the rule that [contact rules](#contact-rules) describe. |
| `The material <n> of the contact rules of a 2D physics world needs a finite friction and restitution of zero or more.` | A table written to `world.contactRules` breaks the rule that [contact rules](#contact-rules) describe. |
| `The option "<key>" of a contact rule of a 2D physics world takes the names of categories or whole numbers of 32 bits.` | A table written to `world.contactRules` breaks the rule that [contact rules](#contact-rules) describe. |
| `Unknown option "<key>".` | An options or filter table has a key that the call does not take. |
| `The world already has a 2D physics world. Destroy it with "destroy" before you give the world one with other options.` | The function `physics2d.world()` got options for a world whose physics world lives. |
| `unknown value '<name>'` | A body type, joint type, drive, force field kind or falloff is not one of the names this page lists. It comes inside a bad argument error. |
| `The type "haylen.Body2D" has no member "<name>".` | A member of a body, shape, joint, world or helper does not exist. The type name changes with the userdata. |
| `The type "haylen.Body2D" has no writable property "<name>".` | A read-only property was written. The type name changes with the userdata. |
| `A physics world needs positive pixels per meter, from 1 to 64 sub-steps and at least one thread.` | The function `physics2d.world()` got a bad scale, sub-step count or thread count. |
| `No 2D physics backend is named "<name>". The registered backends are "<names>".` | The option `backend` of `physics2d.world()` names no registered backend. |
| `The 2D physics backend "<name>" that new worlds take is not registered. The registered backends are "<names>".` | The function `physics2d.world()` creates a world without the option `backend`, and the backend that `physics2d.backend` of `haylen.json` picks is not registered. |
| `The 2D physics backend "<name>" simulates no joints.` | A call or an option needs a [capability](#physics2dcapabilitiesbackend) that the backend of the world does not offer. The end of the sentence says what the backend lacks. |
| `Too many physics worlds exist at once to create another one.` | The function `physics2d.world()` made a physics world while the backend `box2d` holds as many worlds as it can. |
| `A physics world takes from 1 to 64 sub-steps.` | The property `world.subSteps` got a count outside 1 to 64. |
| `A physics speed needs to be finite and zero or more.` | A speed of the world, or the sleep threshold of a body, is negative or not finite. |
| `A step of a 2D physics world takes a time of zero seconds or more.` | The method `world:step()` got a time that is negative or not finite. |
| `The gravity of a 2D physics world must be a vector of two finite numbers.` | The option or the property `gravity` of a world holds a part that is not finite. |
| `The "contactSpring" of a physics world needs a "frequency" and a "damping" above 0.` | The option or the property `contactSpring` of a world got a value that is not positive. |
| `Body transforms need live bodies of this world.` | The list of `world:readTransforms()` or `world:writeTransforms()` holds a body that was destroyed. |
| `This list of bodies belongs to another 2D physics world.` | The method `world:readTransforms()` or `world:writeTransforms()` got a list that another world made. |
| `This 2D body belongs to another 2D physics world.` | A body of another world joined a `BodyList2D`. |
| `The 2D physics body was destroyed.` | A destroyed body joined a `BodyList2D`. |
| `Body transforms take three floats for each body.` | The buffer of `world:readTransforms()` or `world:writeTransforms()` is too short. |
| `the first position is outside the buffer` | The position `first` of `world:readTransforms()` or `world:writeTransforms()` lies outside the buffer. It comes inside a bad argument error. |
| `Only a world created with interpolation blends the transforms of its bodies.` | The method `world:readTransforms()` asked for interpolated transforms of a world without `interpolate`. |
| `A path prediction needs a position, a velocity, a step and a gravity scale of finite numbers.` | The method `world:predictPath()` got a value that is not finite. |
| `A path prediction needs a positive step, from 1 to 65536 steps, and a radius and damping of zero or more.` | The method `world:predictPath()` got bad options. |
| `The <what> of a 2D physics query must be a point of finite numbers within the hundred kilometers around the origin that a 2D world holds.` | A query or a cast got a point, such as the origin of a ray or the center of a circle, that is not finite or lies past the hundred kilometers that a world holds. |
| `The direction of the ray of a 2D physics query must have a length of one. Make the ray with "ray2d" of "haylen.math", which scales its direction.` | A ray cast or a ray of a batch has a direction of another length. |
| `The length of the ray of a 2D physics query must be a number of zero or more, or "math.huge" for a ray without end.` | A ray cast or a ray of a batch has a negative length or one that is not a number. |
| `The radius of a 2D physics query must be a number from 0 to a hundred kilometers.` | The circle of `world:queryCircle()` or the radius of `world:pick()` is negative, not finite or too long. |
| `The rectangle of a 2D physics query must have a width and a height of zero or more. Make it with "fromMinMax" of "haylen.math" from two corners in any order.` | The method `world:queryRect()` got a negative width or height. |
| `The rotation of a 2D physics query must be a finite number of radians.` | A shape cast or `world:overlapShape()` got a rotation that is not finite. |
| `The motion of a shape of a 2D physics query must be a vector of finite numbers no longer than two hundred kilometers.` | A shape cast got a motion that is not finite or too long. |
| `The option "<name>" of <subject> takes the names of categories or whole numbers of 32 bits.` | A `category`, `mask`, `occluders` or `team` is negative, not whole or past 32 bits, where `<subject>` is `a 2D physics filter`, `a 2D physics query`, `a grabber`, `an explosion`, `a 2D sense` or `a 2D noise`. |
| `No 2D collision category is named "<name>".` and the rest of its sentence | A name that `physics2d.categories` of `haylen.json` lacks. |
| `The bodies that a 2D physics query ignores must be live bodies of its world.` | The `ignore` of a query filter names a destroyed body or a body of another world. |
| `A bouncing ray takes from 0 to 1024 bounces.` | The method `world:bounceRay()` got a bounce count outside 0 to 1024. |
| `the ray must have an end` | The method `world:bounceRay()` got a ray without end. It comes inside a bad argument error. |
| `the length must be finite` | The method `world:rayFan()` got an infinite length. It comes inside a bad argument error. |
| `A fan casts at most 65536 rays.` | The method `world:rayFan()` got more than 65536 rays. |
| `A ray batch holds at most 1048576 rays.` | The function `physics2d.newRayBatch()` or the property `batch.size` got more than 1048576 rays. |
| `the ray index is outside the batch` | A method of a ray batch got an index outside the batch. It comes inside a bad argument error. |
| `A 2D physics world casts the ray batch now, so it takes no change until the cast ends.` | A method of a ray batch changed a batch that `world:raycastBatchAsync()` casts. |
| `A 2D physics world casts the ray batch now, so its hits are ready once the cast ends.` | A method of a ray batch read the hits of a batch that `world:raycastBatchAsync()` casts. |
| `A 2D physics world casts a ray batch in the background only with the job system of the engine.` | The method `world:raycastBatchAsync()` ran on a world without the job system of the engine, which only a world of C++ lacks. |
| `The rays of a ray batch take five floats for each ray: the origin, the direction and the length.` | The buffer of `batch:writeRays()` holds too few values. |
| `The hits of a ray batch take six floats for each ray: whether it hit, the distance, the point and the normal.` | The buffer of `batch:readHits()` holds too few values. |
| `the first position is outside the buffer` | The `first` of `batch:writeRays()` or `batch:readHits()` lies outside the buffer. It comes inside a bad argument error. |
| `The body was destroyed.` | A destroyed body was used. |
| `The <value> of a 2D body must be a finite number.` | A rotation, an angular velocity, a gravity scale, a torque or an angular impulse of a body is not finite. |
| `The <value> of a 2D body must be a vector of two finite numbers.` | A position, a linear velocity, a force, an impulse or the point of a push of a body, or the position of a character, holds a part that is not finite. |
| `A body moves only to another world.` | The method `body:moveToWorld()` got the world the body is in. |
| `A physics body needs a finite damping of zero or more.` | A body option or property got a negative or infinite damping. |
| `A physics body needs a finite mass, center of mass and inertia of zero or more.` | The property `body.mass`, `body.inertia` or `body.centerOfMass` got a negative or infinite value. |
| `A physics body moves to a target over a positive time.` | The method `body:moveTo()` got a time that is not positive. |
| `A physics body drops through one-way platforms for a finite time of zero or more.` | The method `body:dropThrough()` or `character:dropThrough()` got a negative or infinite time. |
| `A 2D character needs the option "shape", such as "physics2d.newCapsule({0, -12}, {0, 12}, 12)".` | The method `world:addCharacter()` got no shape. |
| `A 2D character takes a circle or an upright capsule as its shape.` | The method `world:addCharacter()` or `character:switchShape()` got another kind of shape. |
| `The capsule of a 2D character stands upright, with both ends on the vertical line through its origin.` | The method `world:addCharacter()` or `character:switchShape()` got a capsule that leans or stands beside its origin. |
| `A character needs a radius of more than 0.01 meters, a step height of zero or more and a shape that leaves twice its radius above the step height.` | The method `world:addCharacter()` or `character:switchShape()` got a bad size. |
| `A character moves by a vector of two finite numbers.` | The method `character:move()` got a distance that is not finite. |
| `A character needs a strength of zero or more.` | The method `world:addCharacter()` got a negative strength. |
| `A character needs a slope of zero or more and below half pi radians.` | The method `world:addCharacter()` or the property `character.maxSlopeAngle` got a bad slope. |
| `A character needs a finite floor distance of zero or more.` | The method `world:addCharacter()` or the property `character.floorDistance` got a bad floor distance. |
| `The character was destroyed.` | A destroyed character was used. |
| `A physics material needs a finite density, friction, restitution and rolling resistance of zero or more.` | The material options or properties of a body or a child of a compound, or the material options of a rope, ragdoll, vehicle or terrain, are negative or not finite. |
| `A physics material needs a finite tangent speed.` | A body, a child of a compound or a terrain got a tangent speed that is not finite. |
| `A one-way direction needs a finite direction that is not zero.` | The property `body.oneWay` or the option `oneWay` got a zero or infinite vector. |
| `A physics circle needs a positive, finite radius.` | The function `physics2d.newCircle()` got a radius of zero or less. |
| `A physics box needs a positive, finite size.` | The function `physics2d.newBox()` got a width or height of zero or less. |
| `A physics capsule needs a positive, finite radius.` | The function `physics2d.newCapsule()` got a radius of zero or less. |
| `A physics capsule needs finite centers.` | The function `physics2d.newCapsule()` got a center that is not finite. |
| `A physics segment needs two different ends.` | The function `physics2d.newSegment()` got the same point twice. |
| `A physics segment needs finite ends.` | The function `physics2d.newSegment()` got an end that is not finite. |
| `A physics segment needs ends more than 0.005 meters apart.` | A body took a segment whose ends lie in about the same place at the scale of its world. |
| `A physics polygon needs at least three points.` | The function `physics2d.newPolygon()` got fewer than three points. |
| `A physics polygon needs finite points.` | The function `physics2d.newPolygon()` got a point that is not finite. |
| `A physics polygon needs an outline with an area.` | The function `physics2d.newPolygon()` got an outline without area. |
| `A physics polygon needs an outline wider than the collision margin of its world.` | A body took a polygon whose pieces are all thinner than the collision margin of its world. |
| `A physics chain needs finite points.` | The function `physics2d.newChain()` got a point that is not finite. |
| `A physics chain needs at least four points for a loop and two for an open chain.` | The function `physics2d.newChain()` got too few points. |
| `A physics chain needs at least four points for a loop and two for an open chain, each more than 0.005 meters from the one before it.` | A body took a chain whose points lie too close together at the scale of its world. |
| `A physics chain cannot be a sensor.` | A sensor body took a chain, a body with a chain became a sensor, or a chain child of a compound was marked as a sensor. |
| `A child of a physics compound cannot be a compound. List its children in the compound instead.` | The function `physics2d.newCompound()` or the method `body:addChild()` got a compound as a child. |
| `A child of a physics compound needs a finite position.` | A child of a compound got a position that is not finite. |
| `A child of a physics compound needs a finite rotation.` | A child of a compound got a rotation that is not finite. |
| `Only a body whose shape is a compound, or that has no shape, takes children.` | The method `body:addChild()`, `body:removeChild()` or the property `body.childCount` ran on a body whose shape is another kind. |
| `The children to take out of a physics body are indices of its children, each once.` | The list `removed` of `body:changeChildren()` names a child twice. |
| `The 2D body has no child <index>, since its children go from 1 to <count>.` | The method `body:removeChild()` or `body:changeChildren()` got an index outside the children. |
| `Only circles and capsules have a radius.` | The property `shape.radius` was read on another kind of shape. |
| `Only boxes have a size.` | The property `shape.size` was read on another kind of shape. |
| `Only capsules and segments have ends.` | The property `shape.first` or `shape.second` was read on another kind of shape. |
| `Only polygons and chains have points.` | The property `shape.points` was read on another kind of shape. |
| `Only chains close into a loop.` | The property `shape.loop` was read on another kind of shape. |
| `Only compounds have children.` | The property `shape.children` was read on another kind of shape. |
| `A joint needs live bodies of this world, and two different ones when it has a second body.` | A body of a joint, or an end body of a rope, is destroyed, belongs to another world or is given twice. |
| `A filter joint needs a second body.` | The method `world:addJoint()` got a filter joint to the world. |
| `The friction of a 2D joint must be a finite number of zero or more.` | A joint got a `friction` out of range. |
| `Only hinges and sliders have a friction.` | The option or the property `friction` went to a joint of another type. |
| `A distance joint needs a rest length of at least 0.005 meters.` | A distance joint has no `restLength` and anchors in about the same place, or a `restLength` that is negative or too short. |
| `A 2D joint takes both of its limits or neither.` | The method `world:addJoint()` got `lower` without `upper` or `upper` without `lower`. |
| `Only hinges, sliders, wheels and distance joints take limits.` | The method `world:addJoint()` got limits for a joint type without them. |
| `A hinge needs a lower limit that is not above the upper one, both within 0.99 pi radians of zero.` | A hinge got limits in the wrong order or beyond 0.99 pi radians. |
| `A joint needs finite limits whose lower one is not above the upper one.` | A slider, a wheel or a distance joint got limits in the wrong order. |
| `A slider or a wheel needs an axis that is not zero.` | A slider or a wheel got an `axis` of zero. |
| `A joint needs a break force and a break torque of zero or more.` | A break limit is negative. |
| `A joint needs a constraint spring of a positive frequency and a finite damping ratio of zero or more.` | The property `joint.constraintSpring` got a frequency that is not positive or a negative or infinite damping. |
| `A joint motor needs a finite target velocity and target position, and a finite most force and torque of zero or more.` | The option or the property `motor` got a target that is not finite or a negative most force or torque. |
| `Only hinges and sliders drive toward a position.` | A motor of position went to a joint other than a hinge or a slider. |
| `A joint motor in the state "position" drives toward its "targetPosition" alone and takes no "targetVelocity". Leave "targetVelocity" at 0, or drive in the state "velocity".` | A motor of position got a target velocity. |
| `A joint motor in the state "position" drives through its spring, which needs a "frequency" above zero.` | The spring of a motor of position drives nothing. |
| `Only hinges, sliders, wheels and distance joints drive at a velocity.` | A motor of velocity went to a joint without one. |
| `A joint spring needs a finite frequency and damping ratio of zero or more.` | The option or the property `spring`, or the spring of a motor, got a negative or infinite value. |
| `A motor joint needs a finite linear offset.` | The property `joint.linearOffset` got an offset that is not finite. |
| `A motor joint needs a finite angular offset.` | The property `joint.angularOffset` got an angle that is not finite. |
| `A target joint needs a finite target.` | The property `joint.target` got a target that is not finite. |
| `Only target joints have a target.` and the other messages that start with `Only` | A joint property was used on a joint type that lacks it, as [Joint2D properties](#joint2d-properties) lists. |
| `The physics joint was destroyed.` | A destroyed joint was used. |
| `A rope needs from 1 to 4096 segments, two distinct ends and a positive thickness.` | The function `world:addRope()` or `world:addBridge()` got bad options. |
| `A ragdoll needs a positive height, a negative collision group and a stiffness from 0 to 1.` | The function `world:addRagdoll()` got bad options. |
| `unknown ragdoll part` | The method `ragdoll:body()` or `ragdoll:joint()` got an unknown part name. It comes inside a bad argument error. |
| `The controls of a vehicle must be finite numbers.` | The property `forward`, `right` or `brake` of a vehicle got a value that is not finite. |
| `A vehicle needs a chassis and wheels with a size, a suspension travel of zero or more, a negative collision group, a positive acceleration, top speed and brake, air control of zero or more and an anti-roll from 0 to 1.` | The function `world:addVehicle()` got bad options. |
| `A top-down vehicle needs a size, a front axle ahead of the rear one, positive accelerations, speeds, brake, grip and steering speed, a steering lock and rolling drag of zero or more, and a hand brake grip and high speed lock from 0 to 1.` | The function `world:addTopDownVehicle()` got bad options. |
| `The vehicle was destroyed.` | A vehicle whose bodies are gone was used. |
| `A grabber needs a finite pick radius of zero or more.` | The function `world:addGrabber()` or the property `grabber.pickRadius` got a negative or infinite radius. |
| `A grabber needs a finite target.` | The method `grabber:moveTo()` got a target that is not finite. |
| `A grabber needs a positive "strength", and a "spring" with a positive "frequency" and "damping".` | The function `world:addGrabber()` or a property of the grabber got a value that is not positive. |
| `A force field needs a circle, a rectangle or a polygon of at least three points, convex for buoyancy, a direction that is not zero, drags, a density and a minimum distance of zero or more, and a minimum distance for an inverse square falloff.` | The function `world:addForceField()` got bad options. |
| `The values of a force field must be finite numbers.` | An option of `world:addForceField()` or a property of a force field is not finite. |
| `A force field needs a direction that is not zero.` | The property `field.direction` got a zero vector. |
| `A force field needs a density of zero or more.` | The property `field.density` got a negative value. |
| `A force field needs drags of zero or more.` | The property `field.linearDrag` or `field.angularDrag` got a negative value. |
| `An exclusion of a force field needs a size above zero on both axes.` | The `exclusions` of a force field hold one without a size. |
| `An exclusion of a force field moves with a live body of its own world.` | The `body` of an exclusion was destroyed or belongs to another world. |
| `The app has no audio, so no sound occlusion can follow its voices. Keep the plugin "haylen.audio" in the "engine" section of "haylen.json".` | A sound occlusion is added to an app that removed the audio. |
| `A 2D sound occlusion ignores only live bodies of its world.` | A body that a sound occlusion ignores is destroyed or of another world. |
| `A 2D rigid character needs the option "shape", such as "physics2d.newCapsule({0, -12}, {0, 12}, 12)".` | Raised by `world:addRigidCharacter`, as its section explains. |
| `A 2D rigid character needs a shape with an area, such as a capsule.` | Raised by `world:addRigidCharacter` and `rigidCharacter:switchShape`, as their sections explain. |
| `The mass of a 2D rigid character must be a finite number above zero, and its friction and gravity scale finite numbers of zero or more.` | Raised by `world:addRigidCharacter`, as its section explains. |
| `The 2D rigid character was destroyed.` | A rigid character is used after `destroy` or after its body or its world ended. |
| `The 2D sound occlusion was destroyed.` | A sound occlusion is used after `destroy` or after its world ended. |
| `The force field was destroyed.` | A destroyed force field was used. |
| `The terrain was destroyed.` | A destroyed terrain was used. |
| `The fluid was destroyed.` | A destroyed fluid was used. |
| `The grabber was destroyed.` | A destroyed grabber was used. |
| `The tile collision was destroyed.` | A tile collision that ended was used. |
| `An explosion needs a positive and finite radius and a finite impulse.` | The function `world:explode()` or the method `terrain:explode()` got a radius that is not positive and finite, or an impulse that is not finite. |
| `A terrain needs at least 2 by 2 samples, a positive cell size and chunk size, and a tolerance of at least zero.` | The function `world:addTerrain()` got bad options. |
| `The values of a terrain and of the shapes that fill or carve it must be finite numbers.` | An option of `world:addTerrain()`, a circle or a point of a polygon is not finite. |
| `A terrain holds at most 16777216 samples.` | The function `world:addTerrain()` got more than 16777216 samples. |
| `The terrain needs one value per sample.` | The property `terrain.samples` got a list of another length. |
| `The sample is outside the terrain.` | The method `terrain:sample()` got a column or row outside the grid. |
| `A fracture makes from 1 to 1024 pieces.` | The function `physics2d.fracture()` or `physics2d.splitPolygon()` got a piece count outside 1 to 1024. |
| `A fluid needs a positive particle radius, a larger smoothing radius, from 1 to 64 iterations, a viscosity from 0 to 1, and a density, friction, restitution and top speed of zero or more.` | The function `world:addFluid()` got bad options. |
| `The values of a fluid must be finite numbers.` | An option of `world:addFluid()`, or the position, the velocity or the area of `fluid:spawn()` or `fluid:fill()` is not finite. |
| `A fluid holds at most 1048576 particles.` | The function `world:addFluid()` got a `maxParticles` above 1048576. |
| `particles count from 1` | The method `fluid:remove()` got a position below 1. It comes inside a bad argument error. |
| `The fluid has no such particle.` | The method `fluid:remove()` got a position past the last particle. |
| `the buffer needs two values for each particle` | The float buffer of `fluid:readPositions()` or `fluid:readVelocities()` is too short. It comes inside a bad argument error. |
| `The collision property "<name>" of the Tiled layer "<layer>" needs a whole number of 32 bits, from 0 to 4294967295.` | The property `category` or `mask` of a layer of a map of `world:addTileCollision` is not a whole number of 32 bits. |
| `The collision object <id> of the Tiled map has no usable shape. <reason>` | A collision object of a map of `world:addTileCollision` has no area, such as a rectangle of size zero, or a polyline repeats a point. The number is the one that Tiled shows for the object. |
| `A tile object uses the tile "<id>", which no tileset of the map holds.` | A collision object of a map of `world:addTileCollision` uses a tile of no tileset. |
