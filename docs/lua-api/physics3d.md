# 📖 `haylen.physics3d`

The module `haylen.physics3d` makes 3D physics worlds in meters, which Jolt Physics simulates unless the key `backend` of the `physics3d` section of `haylen.json` or a plugin selects another backend. This page lists the functions of the module and every member of its worlds, queries, bodies, joints and shapes. The [3D physics guide](../3d/physics.md) explains worlds, steps, threads, limits, shapes, queries and backends.

```lua
local physics3d = require('haylen.physics3d')
```

## Functions

The module has these functions. Each one is described in the section of what it makes.

| Function | Returns | Section |
| --- | --- | --- |
| [`physics3d.world(world, options)`](#physics3dworldworld-options) | The [`PhysicsWorld3D`](#physicsworld3d) of a world | [PhysicsWorld3D](#physicsworld3d) |
| [`physics3d.backends()`](#physics3dbackends) | The names of the registered backends | [Backends and categories](#backends-and-categories) |
| [`physics3d.capabilities(backend)`](#physics3dcapabilitiesbackend) | What a backend offers besides bodies | [Backends and categories](#backends-and-categories) |
| [`physics3d.category(name)`](#physics3dcategoryname) | The bit of a collision category | [Backends and categories](#backends-and-categories) |
| [`physics3d.categories()`](#physics3dcategories) | The names of the collision categories | [Backends and categories](#backends-and-categories) |
| [`physics3d.newRayBatch(count)`](#physics3dnewraybatchcount) | A [`RayBatch3D`](#raybatch3d) | [RayBatch3D](#raybatch3d) |
| [`physics3d.newSphere(radius, options)`](#physics3dnewsphereradius-options) | A [`CollisionShape3D`](#collisionshape3d) | [CollisionShape3D](#collisionshape3d) |
| [`physics3d.newBox(size, options)`](#physics3dnewboxsize-options) | A `CollisionShape3D` | [CollisionShape3D](#collisionshape3d) |
| [`physics3d.newCapsule(height, radius, options)`](#physics3dnewcapsuleheight-radius-options) | A `CollisionShape3D` | [CollisionShape3D](#collisionshape3d) |
| [`physics3d.newTaperedCapsule(height, topRadius, bottomRadius, options)`](#physics3dnewtaperedcapsuleheight-topradius-bottomradius-options) | A `CollisionShape3D` | [CollisionShape3D](#collisionshape3d) |
| [`physics3d.newCylinder(height, radius, options)`](#physics3dnewcylinderheight-radius-options) | A `CollisionShape3D` | [CollisionShape3D](#collisionshape3d) |
| [`physics3d.newTaperedCylinder(height, topRadius, bottomRadius, options)`](#physics3dnewtaperedcylinderheight-topradius-bottomradius-options) | A `CollisionShape3D` | [CollisionShape3D](#collisionshape3d) |
| [`physics3d.newConvexHull(points, options)`](#physics3dnewconvexhullpoints-options) | A `CollisionShape3D` | [CollisionShape3D](#collisionshape3d) |
| [`physics3d.newMesh(positions, indices, options)`](#physics3dnewmeshpositions-indices-options) | A `CollisionShape3D` | [CollisionShape3D](#collisionshape3d) |
| [`physics3d.newHeightField(heights, sampleCount, options)`](#physics3dnewheightfieldheights-samplecount-options) | A `CollisionShape3D` | [CollisionShape3D](#collisionshape3d) |
| [`physics3d.newPlane(normal, distance, options)`](#physics3dnewplanenormal-distance-options) | A `CollisionShape3D` | [CollisionShape3D](#collisionshape3d) |
| [`physics3d.newCompound(children, options)`](#physics3dnewcompoundchildren-options) | A `CollisionShape3D` | [CollisionShape3D](#collisionshape3d) |
| [`physics3d.newScaled(shape, scale)`](#physics3dnewscaledshape-scale) | A `CollisionShape3D` | [CollisionShape3D](#collisionshape3d) |
| [`physics3d.newOffsetCenterOfMass(shape, offset)`](#physics3dnewoffsetcenterofmassshape-offset) | A `CollisionShape3D` | [CollisionShape3D](#collisionshape3d) |
| [`physics3d.newConvexHullAsync(points, options)`](#asynchronous-shapes) | A promise of a `CollisionShape3D` | [CollisionShape3D](#collisionshape3d) |
| [`physics3d.newMeshAsync(positions, indices, options)`](#asynchronous-shapes) | A promise of a `CollisionShape3D` | [CollisionShape3D](#collisionshape3d) |
| [`physics3d.newHeightFieldAsync(heights, sampleCount, options)`](#asynchronous-shapes) | A promise of a `CollisionShape3D` | [CollisionShape3D](#collisionshape3d) |
| [`physics3d.cutShape(shape, point, options)`](#physics3dcutshapeshape-point-options) | A list of pieces | [Fracture3D](#fracture3d) |
| [`physics3d.splitVoronoi(shape, count, options)`](#physics3dsplitvoronoishape-count-options) | A list of pieces | [Fracture3D](#fracture3d) |
| [`physics3d.piecesFromGltf(document, node, options)`](#physics3dpiecesfromgltfdocument-node-options) | A list of pieces | [Fracture3D](#fracture3d) |
| [`physics3d.newCloth(options)`](#physics3dnewclothoptions) | A [`SoftBodyShape3D`](#softbodyshape3d) | [SoftBodyShape3D](#softbodyshape3d) |
| [`physics3d.newRope(options)`](#physics3dnewropeoptions) | A `SoftBodyShape3D` | [SoftBodyShape3D](#softbodyshape3d) |
| [`physics3d.newSoftBox(options)`](#physics3dnewsoftboxoptions) | A `SoftBodyShape3D` | [SoftBodyShape3D](#softbodyshape3d) |
| [`physics3d.newSoftSphere(options)`](#physics3dnewsoftsphereoptions) | A `SoftBodyShape3D` | [SoftBodyShape3D](#softbodyshape3d) |
| [`physics3d.newSoftBodyShape(options)`](#physics3dnewsoftbodyshapeoptions) | A `SoftBodyShape3D` | [SoftBodyShape3D](#softbodyshape3d) |
| [`physics3d.newSoftBodyShapeAsync(options)`](#physics3dnewsoftbodyshapeasyncoptions) | A promise of a `SoftBodyShape3D` | [SoftBodyShape3D](#softbodyshape3d) |
| [`physics3d.body(component)`](#physics3dbodycomponent) | A [`Body3D`](#body3d) or `nil` | [The body component](#the-body-component) |
| [`physics3d.node(body)`](#physics3dnodebody) | A [node](nodes3d.md) or `nil` | [The body component](#the-body-component) |
| [`physics3d.bodyEvents(component)`](#physics3dbodyeventscomponent) | A [`BodyEvents3D`](#bodyevents3d) | [The body component](#the-body-component) |
| [`physics3d.vehicle(component)`](#physics3dvehiclecomponent) | A [`Vehicle3D`](#vehicle3d) | [Vehicle3D](#vehicle3d) |

### Units

Every distance and position is in meters, every speed in meters per second, every time in seconds, every mass in kilograms, every density in kilograms per cubic meter and gravity in meters per second squared, with `y` up, as the [units of 3D](../3d/coordinates.md#units) list. Vertices, triangles and samples count from one, like a Lua array.

### The body component

The `body3d` component of a [3D node](nodes.md#component) builds a rigid body at the place of its node in the physics world of the [world](nodes.md#world) of its tree, which [`physics3d.world`](#physics3dworldworld-options) gives. A dynamic body moves its node after every update of the scene, blended between the last two steps in a world that interpolates, a kinematic body moves to its node in the steps of the next frame, and a static body stays where it was built, unless the property `sync` chooses the other way. A place or a turn that the app gives the node of a body that moves it, such as for a respawn, teleports the body there, which keeps its velocities. Only the nodes of awake bodies are placed, so bodies at rest cost nothing, as the [guide](../3d/physics.md#bodies-made-of-nodes) explains. A change of a property builds the body again at the place of its node. The body of a node that is off leaves the simulation, so it neither moves nor is hit. Once the node turns on again, the body stands where its node stands and starts at rest. A velocity that the app gives the body while the node is off moves it from there.

```lua
local world = scene.world(self)
physics3d.world(world, {gravity = {0, -9.81, 0}})
local ball = nodes3d.tree(world):add({position = m.vec3(0, 4, 0)}):addComponent('body3d', {shape = 'sphere', size = m.vec3(0.5, 0.5, 0.5), restitution = 0.6})
```

#### physics3d.body(component)

Returns the [`Body3D`](#body3d) that a [`Component`](nodes.md#component) of the type `body3d` built, or `nil` while it waits for a world or for its node to turn on. A component of another type raises `A body of a node needs a component of the type "body3d".`.

#### physics3d.node(body)

Returns the [node](nodes3d.md) whose `body3d` or `vehicle3d` component built the [`Body3D`](#body3d), such as the body that a ray hit, or `nil` for a body that the app added itself and for one that is destroyed.

```lua
local hit = world:raycast(m.ray3d({0, 1, 8}, {0, 0, -1}))
local node = hit and physics3d.node(hit.body)
if node then
    print('The ray hit ' .. node.name)
end
```

#### physics3d.bodyEvents(component)

Returns the [`BodyEvents3D`](#bodyevents3d) of a [`Component`](nodes.md#component) of the type `body3d`, which hears what the body of the component meets. A component of another type raises `The events of a body need a component of the type "body3d".`.

#### Body component properties

The properties of the `body3d` component, which `node:addComponent('body3d', options)` takes and `component:set` changes.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `type` | string | `'dynamic'` | `'static'`, `'kinematic'` or `'dynamic'`. |
| `shape` | string | `'box'` | `'box'`, `'sphere'`, `'capsule'` or `'cylinder'`. |
| `size` | Vec3 | `(1, 1, 1)` | The size of a box in meters, the diameter of a sphere in `x`, and the diameter in `x` and the height in `y` of a capsule or a cylinder. |
| `mass` | number or nil | the mass of the shape | The mass in kilograms. |
| `friction`, `restitution` | number | `0.6`, `0` | The friction and the bounce of the body. |
| `linearDamping`, `angularDamping` | number | `0.05`, `0.05` | How fast the motion and the turn of the body slow down. |
| `gravityScale` | number | `1` | How much gravity pulls the body. |
| `sensor` | boolean | `false` | Whether the body only detects what it overlaps. |
| `contactEvents`, `hitEvents`, `sensorEvents` | boolean | `true`, `false`, `true` | The [events](#bodyevents3d) that the body raises. |
| `sync` | string | `'type'` | Which follows the other: `'type'` lets the type decide, `'body'` makes the node follow the body, and `'node'` makes the body move to its node through its velocities over each frame. A static body keeps `'type'`. |

Another key raises `The "body3d" component has no property "<key>".`, a number that is not finite raises a sentence such as `The property "friction" of the "body3d" component takes a finite number.`, a static body with another sync raises `The property "sync" of the "body3d" component of a static body must be "type", since a static body never moves.`, and a body that does not build, such as one of a size that is not positive, raises `The body of the node "<path>" does not build.` with the reason in the update that builds it.

### Contacts and events

A world reports what happened in a step through the events that [`world:on`](#worldonevent-listener-options) connects to. The listeners run inside `world:step()`, after the bodies moved, on the thread of the frames, in this order: contact begins, contacts that continue, contact ends, hits, sensor begins, sensor ends, bodies that woke, bodies that fell asleep and joint breaks. Within each kind the events come in the order of their bodies, so two runs that step alike report alike. The world gathers every event of a step before the first listener runs, so a listener may destroy bodies, or even step the world again, and every event of the step still arrives. The [guide](../3d/physics.md#contacts-and-events) explains which event suits what.

The switches of each body decide the events it raises, as the options `contactEvents`, `persistEvents`, `hitEvents`, `sensorEvents` and `sleepEvents` of [`world:addBody`](#worldaddbodyoptions) list. A pair of bodies raises a contact event when either of them has the switch on, and a sensor reports a visitor when both have `sensorEvents` on.

The two bodies of a contact come in an order that the world picks, so a listener looks for its body in both, and the normal always points from `first` toward `second`. Every call and every event gives the same value for the same body while a script keeps it, so a table finds what it holds under a body, such as `enemies[hit.body]`, and a body that comes later never finds what belonged to one that went. The state of a body may also stay in `body.data`. A body that is gone, such as the body of a contact that ended because it was destroyed, arrives as `nil`.

#### Contact tables

The listeners of contacts and hits receive the two bodies and a table that tells what the contact did in the step.

| Field | Type | Meaning |
| --- | --- | --- |
| `first`, `second` | Body3D or nil | The two bodies in the events of the world, each `nil` for a body that was destroyed. |
| `point` | Vec3 or nil | The first point of the contact, or `nil` for a contact that ended. |
| `normal` | Vec3 | The direction from the first body toward the second, a unit vector, or zero for a contact that ended. |
| `speed` | number | How fast the bodies closed in along the normal before the step solved them, in meters per second, the fastest over the points. It is about 0 for bodies at rest. With several `collisionSteps`, each one measures its contacts with the velocities it began with. |
| `tangentImpulse` | number | The impulse of friction that the solver applied along the surface to the whole contact in the last collision step, in newton seconds. Friction is solved and reported for each contact, not for each point, so the points carry only their normal impulses. It is 0 for a contact that ended. |
| `points` | list | The up to four points of the contact, each a table with `point`, a Vec3, `separation`, how far apart the bodies are there along the normal in meters, negative while they overlap and positive for a gap that the solver already watches, and `normalImpulse`, the impulse along the normal that the solver applied there in the last collision step, in newton seconds. A contact that ended has none. |

The normal impulse of a body at rest is its weight over one collision step, so a pressure plate or a scale reads the weight that rests on it, the normal impulse of an impact tells how hard it was, and the tangent impulse of the contact tells how hard friction holds or drags a body, such as a crate on a slope or tires that grip.

```lua
world:on('contactBegin', function(contact)
    local impulse = 0
    for _, point in ipairs(contact.points) do
        impulse = impulse + point.normalImpulse
    end
    if impulse > 50 then
        sounds.thud:play({volume = math.min(1, impulse / 500)})
    end
end)
```

#### contactBegin(contact)

Called when two solid bodies start touching, with the [contact table](#contact-tables) of the step that found the contact, which holds the two bodies as `first` and `second`.

```lua
world:on('contactBegin', function(contact)
    local up = contact.first == hero and -contact.normal.y or contact.normal.y
    if (contact.first == hero or contact.second == hero) and up > 0.7 then
        hero.data.grounded = true
    end
end)
```

#### contactPersist(contact)

Called in every step while two solid bodies keep touching, once for the pair whatever the parts of them that touch, when either body has `persistEvents` on. A body that sleeps raises none until it wakes.

```lua
world:on('contactPersist', function(contact)
    if contact.first == conveyor then
        contact.second:applyForce({8, 0, 0})
    elseif contact.second == conveyor then
        contact.first:applyForce({8, 0, 0})
    end
end)
```

#### contactEnd(contact)

Called when two solid bodies stop touching. The contact table has no point, normal or speed. A pair whose body falls asleep still touches, so it raises no end, and when the body wakes the contact goes on without a new begin, or ends after the first step awake if the bodies no longer touch. A body that is destroyed or turned off ends its contacts in the next step.

```lua
world:on('contactEnd', function(contact)
    if contact.first == hero or contact.second == hero then
        hero.data.grounded = false
    end
end)
```

#### hit(contact)

Called when two solid bodies start touching faster than the `hitThreshold` of the world, one meter per second unless the world sets it, when either body has `hitEvents` on. It suits impact sounds, sparks and damage.

```lua
world:on('hit', function(contact)
    sounds.clank:play({volume = math.min(1, contact.speed / 10)})
end)
```

#### sensorBegin(event)

Called when a body starts to overlap a sensor, with a table of `sensor`, the body of the sensor, and `visitor`, the other body.

```lua
world:on('sensorBegin', function(event)
    if event.sensor == finish and event.visitor == hero then
        scene.push(results)
    end
end)
```

#### sensorEnd(event)

Called when a body stops overlapping a sensor, with the same table as `sensorBegin`.

```lua
world:on('sensorEnd', function(event)
    if event.visitor ~= nil then
        event.visitor.gravityScale = 1
    end
end)
```

#### bodyWake(body)

Called for every body with `sleepEvents` on that woke, in the step or since the step before, such as a body that the app woke or a body that was just made awake.

```lua
world:on('bodyWake', function(body)
    body.data.model.visible = true
end)
```

#### bodySleep(body)

Called for every body with `sleepEvents` on that fell asleep in the step, such as debris that can stop being drawn as dynamic.

```lua
world:on('bodySleep', function(body)
    body.data.settled = true
end)
```

#### Contact rules

The property `world.contactRules` holds rules that the world applies to every contact, described as data, so a script sets them as well as C++. The world reads them on the threads of its steps, where no Lua runs, so they cost no call into Lua. The table has three lists, and each one may be left out:

- `ignore` holds pairs of categories whose bodies never touch, even where their filters let them collide. Each entry names its two sides in `first` and `second`, each a category name of `physics3d.categories` in `haylen.json`, a whole number of 32 bits or a list of both, as the option `category` of a body takes. A body matches a side when its category shares a bit with it.
- `ignoreGroups` holds pairs of groups whose bodies never touch. Each entry names two groups other than `0` in `first` and `second`.
- `materials` holds the friction and the restitution of the contacts between the categories of `first` and `second`, which replace what the bodies combine. A rule without `second` matches every body, and a later rule that matches the same contact wins for the values it gives. Each rule gives `friction`, `restitution` or both.

The rules match the categories and groups of the bodies, not those of the children of a compound. Writing the property replaces every rule from the next step on, and reading it returns a new table in the same form, where a material without `second` shows every category, `4294967295`. A table with a mistake raises an error and leaves the rules the world had. The rules decide before the contact listeners of C++, which never hear a pair that the rules keep apart.

```lua
local nodes = require('haylen.nodes')
local physics3d = require('haylen.physics3d')

local world = physics3d.world(nodes.newWorld())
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

### Backends and categories

These functions name the backends that simulate worlds and the collision categories that bodies take.

#### physics3d.backends()

Returns the names of the registered backends in alphabetical order, such as `{'jolt'}`. The built-in backend is `jolt`, and a C++ plugin may register and select another one, as the [guide](../3d/physics.md#backends) explains. A world and a shape take the selected backend unless the option `backend` names another, so one app simulates some worlds with one backend and others with another, each world with shapes of its own backend.

```lua
local nodes = require('haylen.nodes')
local physics3d = require('haylen.physics3d')

print(table.concat(physics3d.backends(), ', ')) -- acme, jolt
local nodesWorld = nodes.newWorld()
local world = physics3d.world(nodesWorld, {backend = 'acme'})
local crate = physics3d.newBox({1, 1, 1}, {backend = 'acme'})
world:addBody({shape = crate, position = {0, 2, 0}})
```

#### physics3d.capabilities(backend)

Returns a table that says what the worlds of a backend offer besides bodies, their steps and their events. The argument is the name of a backend, or nothing for the selected one, and a name that no backend has raises `No 3D physics backend is named "<name>". The registered backends are "<names>".`. The property `capabilities` of a world returns the same table for the backend of the world. The backend `jolt` offers everything. A call that needs what the backend of its world does not offer raises an error with the name of the backend, such as `The 3D physics backend "acme" simulates no joints.`.

| Field | Type | Meaning |
| --- | --- | --- |
| `joints` | boolean | Joints, chains, ragdolls and grabbers. |
| `jointDrives` | boolean | Ragdolls that follow a pose, and the axes and the targets of joints. |
| `articulations` | boolean | Articulations, which also need `ignoredPairs` and `shapeQueries`. |
| `ignoredPairs` | boolean | Bodies that pass through each other, such as the links of an articulation. |
| `rayQueries` | boolean | Ray casts, ray batches, sight, muffled noises, occluded sounds, grabbers and particles that hit the world. |
| `shapeQueries` | boolean | Shape casts, overlaps, force fields, sight and explosions. |
| `contactFilter` | boolean | [Contact rules](#contact-rules) and the contact listeners of C++. |
| `characters` | boolean | Characters. |
| `rigidCharacters` | boolean | Rigid characters. |
| `wheeledVehicles` | boolean | Vehicles on wheels. |
| `trackedVehicles` | boolean | Vehicles on tracks. |
| `softBodies` | boolean | Cloth and other soft bodies. |
| `buoyancy` | boolean | Force fields of the kind `buoyancy`. |
| `snapshots` | boolean | The state hash of a world, and its states in [`haylen.snapshots`](snapshots.md). |
| `mutableCompounds` | boolean | Compounds whose children a body adds, moves and removes. |
| `motionLocks` | boolean | Bodies whose axes are locked. |
| `motionQuality` | boolean | Fast bodies that never pass through what lies on their way. |
| `combineRules` | boolean | Materials that combine by another rule than their average. |
| `originShift` | boolean | Worlds that move to a new origin. |
| `debugDrawing` | boolean | The debug drawing of the world. |

```lua
local world = physics3d.world(nodesWorld)
if world.capabilities.softBodies then
    world:addSoftBody({shape = cloth, position = {0, 4, 0}})
end
```

#### physics3d.category(name)

Returns the bit of a category that `physics3d.categories` of `haylen.json` names, 1 for the first name, 2 for the second, 4 for the third and so on. A name that the list lacks raises a sentence with the names it has.

```lua
local player = physics3d.category('player')
```

#### physics3d.categories()

Returns the names of the categories of `physics3d.categories` in `haylen.json`, in the order of their bits.

## PhysicsWorld3D

A `PhysicsWorld3D`, named `haylen.PhysicsWorld3D` in messages, holds the bodies of a 3D simulation and moves them when the app steps it. Every member of a destroyed world, but `destroyed` and `destroy`, raises `The 3D physics world was destroyed.`. The world keeps every helper that it makes, a ray or shape cast, a force field, a grabber, a character, a vehicle, a boat, a ragdoll, a chain, the physics of a glTF document or a sense of a body, until its `destroy`, until the body that it depends on ends or until the world ends, so a helper acts whether or not the app holds it, and its `valid` turns false once it ended. A sight and a hearing depend on the body that has them, a cast on the body that it moves with, a boat on its hull, a ragdoll on its first part and a chain on its first link.

### physics3d.world(world, options)

Returns the 3D physics world of the [`World`](nodes.md#world) `world`, which a scene owns and [`scene.world`](scene.md#sceneworldscene) returns. The first call makes it empty, with the settings of the `physics3d` section of `haylen.json` that the table `options` changes, and later calls return the same object. The 3D tree of the world builds the [`body3d`](#the-body-component) and `vehicle3d` components of its nodes in it. The table `options` is optional, an unknown key raises `Unknown option "<key>".`, and a value out of its range raises a sentence that names it, such as `The value of "velocitySteps" must be from 2 to 64.`.

A call with options while the physics world lives raises `The world already has a 3D physics world. Destroy it with "destroy" before you give the world one with other options.`. After [`world:destroy()`](#worlddestroy), the next call makes a new physics world with its own options. A destroyed world of nodes raises the sentence of [`World`](nodes.md#world).

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `gravity` | Vec3 or `{x, y, z}` | `{0, -m.standardGravity, 0}` | Gravity in meters per second squared, which pulls every body that gravity moves. |
| `collisionSteps` | integer | `1` | The equal parts of each step, from 1 to 64. Each part finds the collisions and solves them again, which a world of fast bodies needs at a low step rate. |
| `velocitySteps` | integer | `10` | The passes of the velocity solver in each part, from 2 to 64. More passes stack bodies and hold joints more firmly. |
| `positionSteps` | integer | `2` | The passes that push overlapping bodies apart in each part, from 0 to 64. |
| `sleepEnabled` | boolean | `true` | Whether bodies that rest fall asleep, which costs nothing until something wakes them. |
| `timeBeforeSleep` | number | `0.5` | The seconds a body rests before it sleeps. |
| `sleepVelocity` | number | `0.03` | The speed in meters per second under which every point of a body counts as resting. |
| `speculativeContactDistance` | number | `0.02` | The distance in meters at which a contact starts before the bodies touch, which stops fast bodies before they overlap. |
| `penetrationSlop` | number | `0.02` | The overlap in meters that the solver leaves, which keeps resting bodies from jittering. |
| `restitutionThreshold` | number | `1` | The speed in meters per second under which a hit does not bounce. |
| `hitThreshold` | number | `1` | The speed in meters per second above which two bodies that start touching report a [`hit`](#hitcontact). |
| `maxBodies` | integer | `10240` | The most bodies the world holds, from 1 to 8388607. |
| `maxBodyPairs` | integer | `65536` | The most pairs of bodies whose bounds touch in one step, from 1 to 8388607. |
| `maxContactConstraints` | integer | `20480` | The most contacts the world solves in one step, from 1 to 8388607. |
| `threads` | integer | The workers of the engine, up to 4 | The most threads that a step runs on, from 1 to 64, while enough bodies are awake. A step with many `collisionSteps` runs on fewer, as the [guide](../3d/physics.md#threads) explains. |
| `interpolate` | boolean | `false` | Whether the world keeps the transforms of the last two steps of the bodies that move, so they draw smoothly between fixed steps. |
| `enhancedInternalEdgeRemoval` | boolean | `false` | Whether new bodies slide smoothly over the edges inside meshes unless they set their own. |
| `backend` | string | The selected backend | The name of the [backend](#backends-and-categories) that simulates the world, which takes only shapes of that backend. A name that no backend has raises `No 3D physics backend is named "<name>". The registered backends are "<names>".`. |

```lua
local physics3d = require('haylen.physics3d')
local scene = require('haylen.scene')

scene.push({
    load = function(self)
        self.moon = physics3d.world(scene.world(self), {gravity = {0, -1.62, 0}, velocitySteps = 12})
    end,
    fixedUpdate = function(self, seconds)
        self.moon:step(seconds)
    end,
})
```

### world:step(seconds)

Advances the world by the time in seconds, which is zero or more. Step a world in the `fixedUpdate` of a scene with the time it receives, so the simulation keeps the same step whatever the frame rate. A negative time, or one that is not a number, raises `A step of a 3D physics world takes a time of zero seconds or more.`.

```lua
function Scene:fixedUpdate(seconds)
    self.world:step(seconds)
end
```

### world:on(event, listener, options)

Connects the function `listener` to an event of the world and returns its `Connection`, whose `disconnect` ends it. A step calls the listeners of its events once the world advanced, in the order of the table, and the listeners of an event run in the order they connected. A listener that connects while an event runs hears the events from the next one.

| Event | Listener | When |
| --- | --- | --- |
| `contactBegin` | `function(contact)` | Two solid bodies started touching, as [`contactBegin`](#contactbegincontact) describes. |
| `contactPersist` | `function(contact)` | Two solid bodies kept touching, as [`contactPersist`](#contactpersistcontact) describes. |
| `contactEnd` | `function(contact)` | Two solid bodies stopped touching, as [`contactEnd`](#contactendcontact) describes. |
| `hit` | `function(contact)` | Two solid bodies started touching fast, as [`hit`](#hitcontact) describes. |
| `sensorBegin` | `function(event)` | A body started to overlap a sensor, as [`sensorBegin`](#sensorbeginevent) describes. |
| `sensorEnd` | `function(event)` | A body stopped overlapping a sensor, as [`sensorEnd`](#sensorendevent) describes. |
| `bodyWake` | `function(body)` | A body woke, as [`bodyWake`](#bodywakebody) describes. |
| `bodySleep` | `function(body)` | A body fell asleep, as [`bodySleep`](#bodysleepbody) describes. |
| `jointBreak` | `function(joint, info)` | A step broke a joint, as [Breaking joints](#breaking-joints) describes. |
| `destroyed` | `function(world)` | The world ended. A call of `world:destroy` calls its listeners before it returns, and a world that its owner or C++ ends calls them in the next frame, while the object of the world lives. |

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `owner` | table or userdata | the [default owner](events.md#owners), or the world without one | The owner that ends the listener when it ends. A listener of the world that refers to it never keeps it alive. |

A name that the world lacks raises `The 3D physics world has no event "<name>". Its events are "contactBegin", "contactPersist", "contactEnd", "hit", "sensorBegin", "sensorEnd", "bodyWake", "bodySleep", "jointBreak" and "destroyed".`, and an unknown option raises `Unknown option "<key>".`.

```lua
world:on('jointBreak', function(joint, info)
    print('A joint broke with a force of', info.force)
end, {owner = self})
```

### world:addStepHook(phase, hook, options)

Adds a function that `world:step` calls in every step with the time of the step, and returns its [`Connection`](signal.md#connection), whose `disconnect()` takes the function out again. A hook of the phase `'before'` runs before the world advances, where forces apply, and a hook of `'after'` runs once the world advanced, before the listeners of the events of the step. A hook runs once for each step, never once for each body, so a hook that acts on many bodies at once suits Lua, and a helper that acts on every body each step, such as a [force field](#forcefield3d), runs in C++. The table `options` takes `owner`, and a hook ends with its owner, or with the default owner without one. A hook may add and remove hooks and destroy the world, and each phase runs the hooks it held when it began, except those that ended since. A phase that is neither raises a bad argument error with `unknown value`.

```lua
world:addStepHook('before', function(seconds)
    for _, balloon in ipairs(balloons) do
        balloon:applyForce({0, balloon.mass * 12, 0})
    end
end, {owner = self})
```

### world:newBodyList(bodies)

Returns a new [`BodyList3D`](#bodylist3d) of the world, filled with the bodies of the Lua array `bodies` in order, or empty without it. The calls `world:readTransforms` and `world:writeTransforms` take such a list.

```lua
local crates = world:newBodyList()
crates:add(world:addBody({shape = box, position = {0, 2, 0}}))
```

### world:readTransforms(bodies, buffer, first, options)

Copies the position and rotation of every body of the [`BodyList3D`](#bodylist3d) `bodies` into the `FloatBuffer` `buffer`, seven floats for each body in order, `x`, `y`, `z` and the `x`, `y`, `z` and `w` of its rotation, from the position `first`, 1 unless the call names another. The table `options` is optional. With `interpolated` set to `true` in a world made with `interpolate`, the transforms lie between the last two steps by the interpolation of the frame clock. One call syncs thousands of models with their bodies, without a call of Lua for each body.

- A list of another world raises `This list of bodies belongs to another 3D physics world.`.
- A body of the list that was destroyed raises `Body transforms need live bodies of this world.`.
- A buffer without seven values for each body from `first` raises `Body transforms take seven floats for each body.`.
- The value `interpolated` in a world without `interpolate` raises `Only a 3D physics world made with "interpolate" blends the transforms of its bodies.`.

```lua
local transforms = collections.newFloatBuffer(#self.crates * 7)

function Scene:update()
    self.world:readTransforms(self.crates, transforms, 1, {interpolated = true})
    self.view:writeTransforms(self.meshes, transforms)
end
```

The layout is the one of [`world:writeTransforms`](graphics3d.md#worldwritetransformsinstances-buffer-first-options) of a render world, so the buffer places the mesh instances of the bodies as it is.

### world:writeTransforms(bodies, buffer, first)

Teleports every body of the [`BodyList3D`](#bodylist3d) `bodies` to the position and rotation that the buffer holds for it, in the layout of `world:readTransforms`, with its errors. A rotation is normalized, so one that drifted from a length of one still places its body.

### world:destroy()

Ends the world at once with everything it holds. Destroying a destroyed world does nothing.

### world:stats()

Returns a table that tells what the world holds and what its last step cost.

| Field | Type | Meaning |
| --- | --- | --- |
| `bodies` | integer | The rigid bodies of the world. |
| `softBodies` | integer | The soft bodies of the world. |
| `activeBodies` | integer | The rigid and soft bodies that are awake. |
| `stepThreads` | integer | The threads that the last step ran on, or 0 before the first step. |
| `stepTime` | number | The seconds that the last step took. |
| `temporaryMemory` | integer | The bytes of the temporary memory that the steps of the world work in, which the limits of the world size and which grows when a step needs more. |
| `temporaryMemoryPeak` | integer | The most bytes of temporary memory that any step needed. |

### world:stateHash()

Returns an integer that hashes the whole state that the steps advance, bit for bit: the bodies with their contacts and joints, and what every character, vehicle, boat, articulation, ragdoll, chain, grabber and force field keeps besides them, such as its input, its targets and the settings that change while it runs. A setting of a body, such as its friction, shows in the hash with the first step that it changes. Two worlds that receive the same bodies and the same steps give the same hash on every platform, which checks that a replay or a lockstep game stays in step.

```lua
local hash = world:stateHash()
```

### world:save([state])

Saves the state of the world into a new [`WorldState3D`](#worldstate3d), or into the `WorldState3D` it is given, and returns it: every body and soft body with its settings and its shape, every joint with its settings, its motors and its targets, the contacts that the steps advance, the settings and the contact rules of the world, and every character, vehicle, boat, articulation, ragdoll, chain, grabber and [force field](#forcefield3d) with what it keeps. Saving into the same state again reuses its memory. What senses remember and what the step hooks of the app keep stays out of it, and the app keeps it next to the state. A world also joins [`haylen.snapshots`](snapshots.md) as a part with `snapshots.add(name, world)`, which saves it at every step of a simulation this way. The [physics guide](../3d/physics.md#saving-and-restoring-the-state) lists what a state holds.

```lua
local saved = world:save()
world:save(saved)
```

### world:restore(state)

Takes the world back to a `WorldState3D` of `world:save`, so the steps after it run as they ran after the save, with the same `stateHash`. The state restores into the world that saved it or into another one that holds the same bodies, soft bodies, joints and helpers, made in the same order. The bodies draw where the state puts them, without motion between. A state of a world that holds other ones raises `The state of the 3D physics world was saved from a world that holds other bodies, soft bodies or joints, or other characters, vehicles, boats, articulations, ragdolls, chains, grabbers or force fields. Restore it into a world that holds the same ones, made in the same order.` and leaves the world as it was, and a state that no world saved into raises `No 3D physics world saved into this state. Save it with "save" before restoring it.`

```lua
local saved = world:save()
for i = 1, 10 do world:step(1 / 60) end
world:restore(saved)
```

### world:encode()

Returns the portable state of the world as a string of bytes, in a format of Haylen with a version that no update of the physics library changes: the gravity, every body that the app added with its type, the kind of its shape, its place, its velocities, its sleep and its properties, and every joint between those bodies with its state. A game writes it to a save file, and a server sends it to a player who joins a match or to every player to correct their worlds. The bodies of characters and vehicles, soft bodies and the joints that hold them stay out of it, and the app keeps their state itself. The [physics guide](../3d/physics.md#the-portable-state) compares it with `world:save`.

```lua
local bytes = world:encode()
```

### world:decode(bytes)

Takes the world to the portable state of a string of bytes or a data view that `world:encode` made, in this world or in another one that holds the same bodies and joints, made in the same order. The world checks every byte and every value, and its bodies and joints, before it changes anything, so a refused state leaves it as it was. The steps after it run steadily from the bodies where the state puts them, without the contacts that `world:save` keeps, so they follow the steps of the world that saved it closely but not bit for bit. A state that is damaged or was made by another version of Haylen raises `The portable state of a 3D world is damaged or was not made by this version of Haylen.`, and a state of a world that holds other bodies or joints raises `The portable state holds other bodies or joints than this 3D world. Restore it into a world that holds the same bodies and joints, made in the same order, such as a world that loads the same level and adds the same objects.`

```lua
local bytes = world:encode()
other:decode(bytes)
```

### World properties

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `gravity` | Vec3 | read and write | The option `gravity`. |
| `contactRules` | table | read and write | The [contact rules](#contact-rules) of the world, which keep pairs of categories and groups apart and change the materials of contacts. |
| `collisionSteps` | integer | read and write | The option `collisionSteps`. |
| `velocitySteps` | integer | read and write | The option `velocitySteps`. |
| `positionSteps` | integer | read and write | The option `positionSteps`. |
| `sleepEnabled` | boolean | read and write | The option `sleepEnabled`. |
| `timeBeforeSleep` | number | read and write | The option `timeBeforeSleep`. |
| `sleepVelocity` | number | read and write | The option `sleepVelocity`. |
| `speculativeContactDistance` | number | read and write | The option `speculativeContactDistance`. |
| `penetrationSlop` | number | read and write | The option `penetrationSlop`. |
| `restitutionThreshold` | number | read and write | The option `restitutionThreshold`. |
| `maxBodies` | integer | read | The option `maxBodies`, which stays for the life of the world. |
| `maxBodyPairs` | integer | read | The option `maxBodyPairs`, which stays for the life of the world. |
| `maxContactConstraints` | integer | read | The option `maxContactConstraints`, which stays for the life of the world. |
| `threads` | integer | read | The option `threads`, which stays for the life of the world. |
| `interpolate` | boolean | read | The option `interpolate`, which stays for the life of the world. |
| `enhancedInternalEdgeRemoval` | boolean | read and write | The option `enhancedInternalEdgeRemoval`, which the bodies made from then on take. |
| `hitThreshold` | number | read and write | The option `hitThreshold`. |
| `backend` | string | read | The name of the backend that simulates the world. |
| `capabilities` | table | read | What the backend of the world offers, as [`physics3d.capabilities`](#physics3dcapabilitiesbackend) describes. |
| `lastStep` | number | read | The seconds of the last step of the world, 0 before its first step. |
| `bodyCount` | integer | read | The bodies of the world. |
| `activeBodyCount` | integer | read | The bodies that are awake. |
| `destroyed` | boolean | read | Whether the world was destroyed. |

A value written out of its range raises the same sentence as the option, and the world keeps the value it had.

```lua
world.gravity = {0, -3.71, 0}
world.velocitySteps = 14
```

### Queries

A world answers questions about what lies where, without changing anything. A ray cast finds what a line hits, a shape cast finds what a moving shape hits, and the overlap queries find what lies at a point, in a sphere, in a box or under a shape. The [guide](../3d/physics.md#finding-bodies) says which one to use for what.

Every query refuses a point farther than a thousand kilometers from the origin on an axis, with a sentence that names the value, such as `The origin of a 3D physics query must be a point of finite numbers within a thousand kilometers of the origin.`. A ray may reach farther, and a ray without end, of length `math.huge`, reaches as far as the bodies of the world.

#### Hit tables

The ray casts and the shape casts return their hits as tables with these fields.

| Field | Type | Meaning |
| --- | --- | --- |
| `point` | Vec3 | The hit point on the surface of the body. |
| `normal` | Vec3 | The normal of that surface, a unit vector that faces the cast. |
| `distance` | number | How far the cast traveled to the hit, in meters. |
| `fraction` | number | How far along the cast the hit is, from 0 at its start to 1 at its end, and 0 for a ray without end. |
| `body` | Body3D | The body that the cast hit. |
| `shape` | integer or nil | The part of a compound that the cast hit, counted from one, or `nil` for a body of another shape. |

The point, the normal, the distance and the fraction are those of the hits of [`ray:cast`](math.md#raycastshape).

#### Query filters

Every query takes an optional filter table after its shape, or the keys of a filter in its options. An unknown key raises `Unknown option "<key>".`. A query that returns a list also takes the key `results`, a table which it fills from position 1, clears after the last item and returns, so a query that runs every frame with the same table makes no new list.

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `mask` | integer, string or list | every category | The categories that the query finds, as names of `physics3d.categories` or bits, like the `mask` of a body. A body is found when its category shares a bit with the mask. |
| `sensors` | boolean | `false` | Whether the query finds sensors too. |
| `ignore` | Body3D or list | none | The bodies that the query never finds, such as the character that casts the ray. |

A mask that is neither names nor whole numbers of 32 bits raises `The option "mask" of a 3D physics query takes the names of categories or whole numbers of 32 bits.`, and a body to ignore of another world or that is gone raises `The bodies that a 3D physics query ignores must be live bodies of its world.`.

```lua
local physics3d = require('haylen.physics3d')
local m = require('haylen.math')

local sight = m.ray3dBetween(guard.position, player.position)
local blocker = world:raycast(sight, {mask = 'walls', ignore = guard})
local seen = blocker == nil
```

#### world:raycast(ray, filter)

Returns the [hit](#hit-tables) of the `Ray3D` `ray` closest to its start, or `nil`. A ray that starts inside a solid body hits it at distance 0, and a ray of length 0 hits nothing. The function `m.ray3dFromView` of [`haylen.math`](math.md) makes the ray under the pointer.

- A direction of another length than one raises `The direction of the ray of a 3D physics query must have a length of one. Make the ray with "ray3d" of "haylen.math", which scales its direction.`.
- A length that is negative or not a number raises `The length of the ray of a 3D physics query must be a number of zero or more, or "math.huge" for a ray without end.`.

```lua
local ray = m.ray3dFromView(viewProjection, pointer)
local hit = world:raycast(ray)
if hit then
    selected = hit.body
end
```

#### world:raycastAny(ray, filter)

Returns a hit of the ray, or `nil`, and stops at the first hit it finds instead of the closest one, so it costs less where only a yes or a no matters, such as a line of sight.

```lua
local blocked = world:raycastAny(m.ray3dBetween(eye, target), {mask = 'walls'}) ~= nil
```

#### world:raycastAll(ray, filter)

Returns the list of the hits of every surface that the ray enters, from its start, such as each wall that a bullet passes through.

```lua
for _, hit in ipairs(world:raycastAll(m.ray3d(muzzle, aim, 50))) do
    hit.body:applyImpulse(aim * 4, hit.point)
end
```

#### world:castShape(shape, position, motion, options)

Moves the `CollisionShape3D` `shape` from `position` by the `Vec3` `motion` and returns the [hit](#hit-tables) closest to the start, or `nil`. A shape that overlaps a body where it starts hits it at the fraction 0, and a shape that does not move hits nothing. The table `options` takes `rotation`, a `Quat`, with the keys of a [filter](#query-filters).

- A mesh, a heightfield or a plane raises `A 3D physics query takes a shape with a volume, and a <kind> has none. Give the query a convex shape or a compound of convex shapes.`.
- A motion longer than two thousand kilometers raises `The motion of a shape of a 3D physics query must be a vector of finite numbers no longer than two thousand kilometers.`.
- A rotation of another length than one raises `The rotation of a 3D physics query must be a quaternion of length one.`.

```lua
local feet = physics3d.newSphere(0.3)
local ground = world:castShape(feet, hero.position, {0, -0.5, 0}, {ignore = hero})
local grounded = ground ~= nil and ground.normal.y > 0.7
```

#### world:castShapeAny(shape, position, motion, options)

Returns a hit of the moving shape, or `nil`, and stops at the first hit it finds.

```lua
local free = world:castShapeAny(crate, spawn, {0, -2, 0}) == nil
```

#### world:castShapeAll(shape, position, motion, options)

Returns the list of every hit of the moving shape, from its start.

```lua
local swept = world:castShapeAll(blade, hand, {0, 0, -1.5}, {ignore = knight})
```

#### world:collideShape(shape, position, options)

Returns the list of every part of a body that the shape overlaps where it stands, as tables with `body`, `point`, `normal`, `depth` and `shape`, the part of a compound counted from one. The point is the deepest point of the overlap on the surface of the body. The normal is the unit normal of that surface, which points the way that pushes the shape out of the body. The field `depth` is how deep the shape reaches into the body, in meters. The table `options` takes `rotation` with the keys of a [filter](#query-filters).

```lua
for _, overlap in ipairs(world:collideShape(crate, spawn, {rotation = turn})) do
    spawn = spawn + overlap.normal * overlap.depth
end
```

#### world:overlapShape(shape, position, options)

Returns the list of the bodies that the shape overlaps where it stands, each once, such as the bodies in the swing of a sword.

```lua
local struck = world:overlapShape(blade, hand, {rotation = swing})
```

#### world:queryPoint(point, filter)

Returns the list of the bodies whose shape holds the point. A mesh, a heightfield and a plane hold no point, since they have no inside.

```lua
local inside = world:queryPoint(cursor, {sensors = true})
```

#### world:querySphere(sphere, filter)

Returns the list of the bodies whose shape overlaps the `Sphere3D` `sphere`, each once, such as the bodies in the blast of an explosion. A radius that is negative or past a thousand kilometers raises `The radius of the sphere of a 3D physics query must be a number from 0 to a thousand kilometers.`.

```lua
for _, body in ipairs(world:querySphere(m.sphere3d(blast, 4))) do
    if body.type == 'dynamic' then
        body:applyImpulse((body.position - blast):normalized() * 30)
    end
end
```

#### world:queryBox(box, filter)

Returns the list of the bodies whose bounds overlap the `Box3D` `box`. Only the broad phase answers it, so it costs the least. It also finds the bodies near the box whose bounds reach into it, such as the candidates of a selection that the app checks further. A box whose smallest corner lies above its largest one on an axis raises `The box of a 3D physics query must have its smallest corner at or below its largest corner on every axis.`.

```lua
local candidates = world:queryBox(m.box3d(dragStart:min(dragEnd), dragStart:max(dragEnd)))
```

#### world:raycastBatch(batch, filter)

Casts every ray of a [`RayBatch3D`](#raybatch3d) and keeps the closest hit of each one in the batch. The rays spread over the workers of the job system, so thousands of rays, such as the sensors of many agents, cost a fraction of separate calls. The batch keeps the world, which hands out the bodies of its hits.

```lua
world:raycastBatch(lidar, {mask = 'walls'})
```

#### world:raycastBatchAsync(batch, filter)

Casts the batch on the workers while the frames go on and returns a promise that resolves with the batch once every ray is cast. Until then the batch takes no change. A call that changes the world, such as a step, first finishes the casts, so the batch always sees the world as it was when the call began.

The filter also takes two keys of the call, which `world:raycastBatch` does not take:

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `owner` | table or userdata | the [default owner](events.md#owners) | Gives the call up when the owner ends first. The promise then rejects with the code `cancelled`, which never stops the app. |
| `cancel` | `Cancellation` | none | Gives the call up when [`haylen.newCancellation`](haylen.md#haylennewcancellation) cancels it first, as the owner does. |

```lua
async.spawn(function()
    local cast = world:raycastBatchAsync(lidar):await()
    cast:readHits(points)
end)
```

### Explosions

#### world:explode(options)

Pushes the dynamic bodies around a point away from it at once and returns a list of `{body, point, impulse}` tables, with the point of each body that the blast reached and the impulse it took, a Vec3. A ray from the center toward each body finds the point of its surface that faces the blast, so a body hit off its middle spins. The impulse fades with the distance to the nearest side of the body, so a long beam whose end lies next to the blast takes nearly all of it. The table `options` is required, and an unknown key raises `Unknown option "<key>".`. A radius that is not positive or an impulse that is not finite raises `An explosion needs a positive and finite "radius" and a finite "impulse".`.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `center` | Vec3 | `{0, 0, 0}` | The center of the blast. |
| `radius` | number | `5` | The reach of the blast in meters. |
| `impulse` | number | `100` | The impulse at the center in newton seconds. |
| `falloff` | string | `'linear'` | How the impulse fades toward the radius: `'none'`, `'linear'` or `'quadratic'`. |
| `occlusion` | boolean | `false` | Spares the bodies behind other bodies, as seen from the center. A body that holds the center shields every other. |
| `mask` | string, integer or list | every category | The categories of the bodies that the blast reaches and that shield others. |

```lua
for _, hit in ipairs(world:explode({center = barrel.position, radius = 6, impulse = 400, occlusion = true})) do
    hit.body.data.health = hit.body.data.health - hit.impulse:length()
end
```

### Senses

The senses give the agents of a world what they see and hear, and publish it into the [perception](ai.md#perceptions) of each agent. A [sight](#sight3d) and a [hearing](#hearing3d) sit on the body of an agent, look and listen after every step of the world in C++, and the perception calls its listeners as `world:step` returns. The sights of a step cast their rays of line of sight together on the job system, so a world of a thousand guards makes no call of Lua for each one. Teams are the collision categories of the bodies. The [AI guide](../core/ai.md#perception) explains how senses, memory and decisions fit together.

#### world:reportNoise(position, options)

Reports a noise at the `Vec3` `position`, which every hearing of the world hears in the next step when it lies within the range of the hearing and of the noise. A noise is as loud as its `loudness` at its position and fades to nothing at its `range`. The table `options` is optional, and an unknown key raises `Unknown option "<key>".`.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `range` | number | `10` | How far the noise carries, in meters. |
| `loudness` | number | `1` | How loud it is at its position, from 0 to 1. |
| `source` | Body3D | none | The body that made it, which its hearers perceive. A noise without a body is perceived with a `target` of `nil`. |
| `team` | string, integer or list | the category of the source | The categories of the noise, which the `mask` of a hearing reads. A noise without a source and a team reaches every hearing. |

- A range of zero or less raises `The range of a noise must be a finite number of meters above zero.`.
- A loudness out of 0 to 1 raises `The loudness of a noise must be a number from 0 to 1.`.
- A source of another world raises `The source of a noise must be a live body of the world of its senses.`.

```lua
function level:fixedUpdate(seconds)
    if self.player.linearVelocity:length() > 4 then
        self.world:reportNoise(self.player.position, {range = 12, source = self.player})
    end
    self.world:step(seconds)
end
```

#### Senses3D

A `Senses3D`, named `haylen.Senses3D` in messages, holds the sights, hearings and noises of one world, which the first sight, hearing or noise of the world makes. The world keeps it for itself, so an app never holds one. It has no methods or properties.

## BodyEvents3D

A `BodyEvents3D` hears the contacts and the sensors of the body that a `body3d` component built, seen from that body, so a node reacts to what it touches without looking for its body in every event of the world. The function [`physics3d.bodyEvents`](#physics3dbodyeventscomponent) returns it. It stays the same while the component lives, however often a change of its properties builds the body again.

```lua
local physics3d = require('haylen.physics3d')

local crate = node:addComponent('body3d', {shape = 'box'})
physics3d.bodyEvents(crate):on('contactBegin', function(event)
    print('Touched', event.node and event.node.name or 'the ground')
end, {owner = self})
```

### BodyEvents3D properties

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

The table holds `body`, the [`Body3D`](#body3d) of the component, `other`, the body it met, and `node`, the node whose `body3d` or `vehicle3d` component built the other body, or `nil` for a body that the app added itself. The events of contacts also hold the fields of the [contact tables](#contact-tables), whose `normal` points from `body` toward `other`. A body that is gone, such as one that a listener destroyed, arrives as `nil`.

The listeners run inside `world:step()`, after the bodies moved, and may change nodes, components and bodies. The world gathers every event of a step before the first one runs, so an event of a body that a listener removed still arrives. The switches of either body raise a contact, as [contacts and events](#contacts-and-events) explains.

## BodyList3D

A `BodyList3D`, named `haylen.BodyList3D` in messages, is an ordered list of bodies of one world, which [`world:newBodyList`](#worldnewbodylistbodies) makes. The engine reads it in place, so `world:readTransforms` and `world:writeTransforms` walk no Lua table and a frame that hands thousands of bodies over runs no Lua for each one. A list reads like a Lua array, and `ipairs` walks it.

| Member | Meaning |
| --- | --- |
| `list[index]` | The body at the position, or `nil` past the ends. |
| `#list` | The number of bodies. |
| `list[index] = body` | Replaces the body at the position, or adds one at `#list + 1`. |
| `list:add(body)` | Adds the body after the last one. |
| `list:remove(index)` | Takes the body at the position out, or the last one without a position, moves the later ones down and returns it. |
| `list:clear()` | Takes every body out. |

- A body of another world raises `This 3D body belongs to another 3D physics world.`.
- A body that was destroyed raises `The 3D physics body was destroyed.` when it joins. A body that the list holds when it is destroyed stays in the list until the app takes it out, and the calls that read the list raise their error for it.
- A position outside `1` to `#list + 1` raises `The list holds <count> values, so a value goes at a position from 1 to <count + 1>.`, and `nil` raises `A list holds no nil. Take a value out with "remove".`.
- A position that `remove` does not hold raises `The list holds <count> values, so it has no position <index> to remove.`, and an empty list raises `The list is empty, so it has nothing to remove.`.

```lua
local crates = world:newBodyList()
for index = 1, 100 do
    crates:add(world:addBody({shape = box, position = {index, 2, 0}}))
end
crates:remove():destroy() -- Takes the last crate out and destroys it.
```

## WorldState3D

A `WorldState3D` is the state of a world at one moment, which [`world:save`](#worldsavestate) makes and [`world:restore`](#worldrestorestate) takes back. It is a snapshot for rollback, replays and tests that lives in the memory of the app while it runs, and has no fields or methods. It is no save file and no network message, so it is never written to a file or sent: the players of a rollback game send each other their inputs and compare [`world:stateHash()`](#worldstatehash) to find out when their worlds went apart, as the [physics guide](../3d/physics.md#saving-and-restoring-the-state) explains.

```lua
local saved = world:save()
print(type(saved)) -- userdata
```

## StepHooks3D

A `StepHooks3D`, named `haylen.StepHooks3D` in messages, holds the step hooks that [`world:addStepHook`](#worldaddstephookphase-hook-options) adds to a world. The world keeps it for itself, so an app never holds one. It has no methods or properties.

## RayBatch3D

A `RayBatch3D`, named `haylen.RayBatch3D` in messages, holds rays that [`world:raycastBatch`](#worldraycastbatchbatch-filter) casts together, with the closest hit of each one. The function `physics3d.newRayBatch` makes one. Rays count from 1, and an index outside the batch raises a bad argument error with `the ray index is outside the batch`. The batch keeps its storage, so casting the same number of rays again allocates nothing, and its float buffers move every ray and every hit in one call. A change to a batch that a world casts in the background raises `A 3D physics world casts the ray batch now, so it takes no change until the cast ends.`, and reading its hits then raises `A 3D physics world casts the ray batch now, so its hits are ready once the cast ends.`, since the threads of the cast write them.

### physics3d.newRayBatch(count)

Makes a batch of `count` rays of length zero, 0 by default. A batch holds up to 1048576 rays, and a larger count raises `A ray batch holds at most 1048576 rays.`.

```lua
local lidar = physics3d.newRayBatch(360)
for index = 1, lidar.size do
    local angle = math.rad(index)
    lidar:setRay(index, m.ray3d(head, {math.cos(angle), 0, math.sin(angle)}, 30))
end
world:raycastBatch(lidar)
```

### batch:setRay(index, ray)

Sets the ray at the index to the `Ray3D` `ray`.

```lua
lidar:setRay(1, m.ray3d(head, m.forward(), 30))
```

### batch:ray(index)

Returns the `Ray3D` at the index.

```lua
print(lidar:ray(1).length) -- 30.0
```

### batch:hit(index)

Returns the [hit](#hit-tables) of the ray at the index from the last cast, or `nil` for a ray that hit nothing.

```lua
local hit = lidar:hit(1)
```

### batch:body(index)

Returns the body that the ray at the index hit in the last cast, or `nil`.

```lua
local seen = lidar:body(1)
```

### batch:writeRays(buffer, first)

Sets every ray of the batch from the `FloatBuffer` `buffer`, seven floats for each ray in order, from the position `first`, 1 unless the call names another. The floats of a ray are the `x`, `y` and `z` of its origin, the `x`, `y` and `z` of its direction and its length. A buffer without seven floats for each ray raises `The rays of a ray batch take seven floats for each ray: the origin, the direction and the length.`.

```lua
local rays = collections.newFloatBuffer(lidar.size * 7)
lidar:writeRays(rays)
```

### batch:readHits(buffer, first)

Copies the hit of every ray into the `FloatBuffer` `buffer`, eight floats for each ray in order, from the position `first`. The floats of a hit are 1, the distance, the `x`, `y` and `z` of the point and the `x`, `y` and `z` of the normal, and a miss writes eight zeros. A buffer without eight floats for each ray raises `The hits of a ray batch take eight floats for each ray: whether it hit, the distance, the point and the normal.`.

```lua
local hits = collections.newFloatBuffer(lidar.size * 8)
lidar:readHits(hits)
```

### RayBatch3D properties

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `size` | integer | read and write | The number of rays. A larger size adds rays of length zero. |
| `casting` | boolean | read | Whether a world casts the batch in the background now. |

## Raycast3D

A `Raycast3D`, named `haylen.Raycast3D` in messages, is a ray that its world casts after every step, in C++, and whose closest hit stays until the next step. It suits the check of a character for the ground under its feet or the sight of a turret, since the app reads `cast.hit` when it needs it, without a call of Lua for each step. A ray that moves with a body has its origin and direction in the space of that body and never hits it. Its world keeps the cast until its `destroy`, until the body that it moves with ends or until the world ends. Every member raises `The 3D physics world of the cast was destroyed.` once its world is gone.

### world:addRaycast(options)

Makes a ray cast of the world. The table `options` is optional, and an unknown key raises `Unknown option "<key>".`.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `body` | Body3D | none | The body that the ray moves with. |
| `origin` | Vec3 | `{0, 0, 0}` | Where the ray starts, in the space of the body when it has one. |
| `direction` | Vec3 | `{0, -1, 0}` | Where the ray points, which the cast scales to a length of one. |
| `length` | number | `1` | How far the ray reaches, or `math.huge` for a ray without end. |
| `enabled` | boolean | `true` | Whether the ray casts. |
| `mask`, `sensors`, `ignore` | | | The keys of a [query filter](#query-filters). |

- A direction of zero raises `The direction of a ray cast must be a vector of finite numbers that is not zero.`.
- A body of another world raises `The body that a ray cast moves with must be a live body of its world.`.
- The cast ends with its body: at once with `body:destroy()`, and in the next step when the body went another way, such as with its node. An `update` between the two raises `The body that a ray cast moves with was destroyed. Destroy the ray cast with its body.`.

```lua
local feet = world:addRaycast({body = hero, origin = {0, -0.9, 0}, length = 0.2, mask = 'ground'})

function Scene:fixedUpdate(seconds)
    self.world:step(seconds)
    self.grounded = feet.hit ~= nil
end
```

### cast:update()

Casts again at once, as the step does, which suits a cast that the app moved since the step.

```lua
feet:update()
```

### cast:destroy()

Stops the cast at once and forgets its hit. Destroying a destroyed cast does nothing.

```lua
feet:destroy()
```

### Raycast3D properties

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `hit` | table or nil | read | The [hit](#hit-tables) of the last cast, or `nil`. |
| `ray` | Ray3D | read | The ray in the world as it stands now. |
| `origin`, `direction`, `length` and `enabled` | | read and write | The options of the same names. |
| `mask`, `sensors` and `ignore` | | read and write | The filter of the ray. A body to ignore that is destroyed leaves the list by itself. |
| `valid` | boolean | read | Whether the cast and its world live. |

## ShapeCast3D

A `ShapeCast3D`, named `haylen.ShapeCast3D` in messages, is a solid shape that its world moves by its motion after every step, in C++, and whose closest hit stays until the next step, such as feet that look for ground wider than a ray or the reach of a sword. A shape that overlaps a body where it starts hits it at the fraction 0. A cast that moves with a body has its position, rotation and motion in the space of that body and never hits it. Its world keeps it until its `destroy`, until the body that it moves with ends or until the world ends.

### world:addShapeCast(options)

Makes a shape cast of the world. The table `options` needs `shape`, and an unknown key raises `Unknown option "<key>".`. Without a shape it raises `A shape cast needs the option "shape", such as "physics3d.newSphere(0.3)".`.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `shape` | CollisionShape3D | required | The shape that moves, which needs a volume. |
| `body` | Body3D | none | The body that the cast moves with. |
| `position` | Vec3 | `{0, 0, 0}` | Where the shape starts. |
| `rotation` | Quat | no turn | How the shape turns. |
| `motion` | Vec3 | `{0, -1, 0}` | How far and where the shape moves. |
| `enabled` | boolean | `true` | Whether the shape casts. |
| `mask`, `sensors`, `ignore` | | | The keys of a [query filter](#query-filters). |

```lua
local sweep = world:addShapeCast({body = knight, shape = physics3d.newBox({0.2, 0.2, 1.4}), position = {0.6, 1.2, 0}, motion = {0, 0, -1}})
```

### ShapeCast3D properties

The methods `cast:update()` and `cast:destroy()` work as those of a [`Raycast3D`](#castupdate).

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `hit` | table or nil | read | The [hit](#hit-tables) of the last cast, or `nil`. |
| `shape`, `position`, `rotation`, `motion` and `enabled` | | read and write | The options of the same names. |
| `mask`, `sensors` and `ignore` | | read and write | The filter of the cast. A body to ignore that is destroyed leaves the list by itself. |
| `valid` | boolean | read | Whether the cast and its world live. |

## ForceField3D

A `ForceField3D`, named `haylen.ForceField3D` in messages, is an area of a world that acts on the awake dynamic bodies inside it before every step, in C++ without a call of Lua for each body. The function `world:addForceField` makes one. A field never wakes a body, so bodies that rest inside it fall asleep, and a change of a property wakes the bodies inside it. Its world keeps the field until it is destroyed or the world ends, and every member but `valid` and `destroy` raises `The 3D physics world of the force field was destroyed.` once its world is gone.

### world:addForceField(options)

Makes a force field of the world. The table `options` is required, and an unknown key raises `Unknown option "<key>".`.

- A `'radial'` field pulls toward its center, like a magnet or the gravity of a small planet, and pushes away with a negative strength.
- A `'directional'` field pushes along `direction`, like an area of other gravity or a jet of air.
- A `'vortex'` field swirls around `direction`, counterclockwise as seen from where it points.
- A `'wind'` field is air that moves along `direction` at the speed `strength` and drags each body toward its velocity by the share `airDrag` of the difference each second, and drags each [soft body](#softbody3d) whose bounds have their center inside as [`softBody:applyWind`](#softbodyapplywindair-drag-seconds-options) does. The other kinds act on rigid bodies alone.
- A `'buoyancy'` field is water, whose surface is the top face of its box, which its `waves` move. It floats each body by the volume it has under the plane that fits the surface over the footprint of the body, through the point over its center of mass, with the density of the water against that of the body, so a body lighter than the water floats and a heavier one sinks, and carries it along the velocity of the water there.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `kind` | string | `'radial'` | `'radial'`, `'directional'`, `'vortex'`, `'wind'` or `'buoyancy'`. |
| `position` | Vec3 | `{0, 0, 0}` | The center of the area. |
| `rotation` | Quat | no turn | How a box turns, with its direction. |
| `radius` | number | `0` | A positive radius makes the area a sphere. |
| `size` | Vec3 | `{0, 0, 0}` | Without a radius, the area is a box of this size. Water needs a box. |
| `strength` | number | `0` | The acceleration in meters per second squared, the force in newtons without `acceleration`, or the speed of the air of wind in meters per second. |
| `direction` | Vec3 | `{0, -1, 0}` | Where a directional field pushes, the axis of a vortex or where wind blows, turned by the rotation. |
| `falloff` | string | `'none'` | How the strength fades from the center: `'none'`, `'linear'`, to zero at the radius or the corners of a box, or `'inverseSquare'`, beyond `minDistance`, like gravity. |
| `minDistance` | number | `0` | The distance within which an inverse square fade stays at full strength, which it needs above zero. |
| `acceleration` | boolean | `true` | Whether the strength accelerates every body the same, or pushes as a force, which moves light bodies further. |
| `replaceGravity` | boolean | `false` | Whether the field cancels the gravity of the world for the bodies inside it, as an area of other gravity does. |
| `linearDrag`, `angularDrag` | number | `0` | The share of their speed and of their turn that the bodies inside lose each second. In water they are the drags of the water, which suit about 0.5 and 0.01. |
| `airDrag` | number | `1` | The share of the difference with the velocity of the air that wind takes each second. |
| `density` | number | `1000` | The density of water in kilograms per cubic meter. |
| `flow` | Vec3 | `{0, 0, 0}` | The velocity of water in meters per second. |
| `waves` | list or GerstnerWaves3D | none | The waves of water, a [`GerstnerWaves3D`](math.md#gerstnerwaves3d) or a list of its waves, in the space of the box. Bodies bob on them and drift with the motion of the water in them. |
| `flowMap` | list of numbers or FloatBuffer | none | The current of each place of water, two numbers for each place, the velocity along `x` and `z` of the box, which adds to `flow`, such as a river that runs faster in its middle. The places form a grid over the top face of the box, row by row from its corner at negative `x` and `z`, and a point between them takes the four nearest. |
| `flowMapColumns` | integer | `0` | The places in each row of the flow map, along `x`. |
| `exclusions` | list | none | Boxes where the water never reaches, tables `{body, position, rotation, size}`, such as the hold of a boat below the water line, so a body whose center of mass lies inside floats on nothing. A box with a `body` moves with it in its space, and never takes the water away from that body itself. |
| `mask` | string, integer or list | every category | The categories of the bodies that the field acts on. |
| `enabled` | boolean | `true` | Whether the field acts. |

A body is inside a field when its center of mass is, and water floats every body whose bounds reach its box. An area without size raises `A 3D force field needs a positive "radius" for a sphere or a positive "size" on every axis for a box.`, water with a radius raises `A 3D force field of water needs a box, whose top face is its surface. Give it a "size" instead of a "radius".`, and a direction of zero raises `A 3D force field needs a finite "strength" and "flow" and a finite "direction" that is not zero.`. A flow map whose numbers do not fill its rows raises `The flow map of a 3D force field holds finite velocities that fill rows of "flowMapColumns" each.`, and an exclusion with a body of another world raises `An exclusion of a 3D force field moves with a live body of its own world.`.

```lua
local planet = world:addForceField({kind = 'radial', radius = 40, strength = 12, replaceGravity = true})
local pool = world:addForceField({kind = 'buoyancy', position = {0, -2, 0}, size = {20, 4, 20}, linearDrag = 0.5, angularDrag = 0.05})
local sea = world:addForceField({
    kind = 'buoyancy', position = {0, -50, 0}, size = {2000, 100, 2000}, linearDrag = 0.5, angularDrag = 0.05,
    waves = {{direction = {1, 0.2}, wavelength = 30, amplitude = 0.8, steepness = 0.6}, {direction = {-0.4, 1}, wavelength = 9, amplitude = 0.2}},
    exclusions = {{body = ship, position = {0, -0.5, 0}, size = {4, 2, 12}}},
})
```

### field:surface(point)

Returns the point of the surface of the water above or below `point`, with its waves at the time of the field, the normal of the surface there and the velocity of the water there, from its flow, its flow map and its waves, such as for a camera that dips under the water or a buoy placed on it.

```lua
local surface, normal = sea:surface(camera.position)
local underwater = camera.position.y < surface.y
```

### field:contains(point)

Returns `true` when `point` lies in the area of the field, which for water is under its surface with its waves at the time of the field, such as for a sound that plays only while the camera is under the water.

```lua
if sea:contains(camera.position) then
    print('The camera is under the water.')
end
```

### field:setFlowMap(map, columns)

Gives the water another flow map, the numbers of the option `flowMap` with the places in each row, or takes the map away with `nil`, such as for a river that swells after the rain. A map whose numbers do not fill its rows raises the sentence of the options.

```lua
river:setFlowMap({0.5, 0, 2, 0, 0.5, 0}, 1)
river:setFlowMap(nil)
```

### field:exclusionBoxes()

Returns the boxes of the exclusions of the water where they lie now, a list of [`Obb3D`](math.md#obb3d), each moved and turned with its body, without the exclusions of destroyed bodies, such as for the `exclusions` of the [water of the renderer](graphics3d.md#water3d), which cuts them away, so a dry hold shows dry.

```lua
water.exclusions = sea:exclusionBoxes()
```

### field:destroy()

Stops the field at once and wakes the bodies inside it, so what floated in it falls. Destroying a destroyed field does nothing.

```lua
pool:destroy()
```

### ForceField3D properties

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `kind`, `position`, `rotation`, `radius`, `size`, `strength`, `direction`, `falloff`, `minDistance`, `acceleration`, `replaceGravity`, `linearDrag`, `angularDrag`, `airDrag`, `density`, `flow`, `mask` and `enabled` | | read and write | The options of the same names. A value that the options refuse raises the same sentence. |
| `waves` | GerstnerWaves3D | read and write | The waves of water. Writing takes a `GerstnerWaves3D` or a list of waves. |
| `exclusions` | list | read and write | The boxes where the water never reaches, a new list of the tables of the option, without those whose body was destroyed. Writing takes a whole list, so a change of one box writes the list back. |
| `time` | number | read and write | The time of the waves in seconds, which every step of the world advances while the field is enabled, so a renderer that draws the same waves reads it. |
| `bounds` | Box3D | read | The box that holds the area in the world, with the highest crest of its waves. |
| `bodyCount` | integer | read | The bodies that the last step acted on. |
| `valid` | boolean | read | Whether the field and its world live. |

## Grabber3D

A `Grabber3D`, named `haylen.Grabber3D` in messages, is a hand that drags a dynamic body with a mouse, a finger or a controller. The function `world:addGrabber` makes one. It holds a body by the point it took, and before every step it pulls that point toward its target with a soft spring, in C++, whose force stays below `strength` times the weight of the body under standard gravity, so a heavy body follows slower than a light one and nothing it holds flies off. A body that stops being dynamic or is destroyed slips out of the hand. Its world keeps it until it is destroyed or the world ends. Every member but `valid` and `destroy` raises `The 3D physics world of the grabber was destroyed.` once its world is gone.

### world:addGrabber(options)

Makes a grabber of the world. The table `options` is optional, and an unknown key raises `Unknown option "<key>".`. A strength, frequency or damping ratio that is not positive raises `A 3D grabber needs a positive and finite "strength", and a "spring" with a positive and finite "frequency" and "damping".`.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `strength` | number | `30` | The most force, as a multiple of the weight of the body under standard gravity. |
| `spring` | table | `{frequency = 5, damping = 0.7}` | The spring that pulls, with its frequency in hertz and the ratio of its damping, where 1 stops without a swing. A key that the table lacks keeps its default. |
| `mask` | string, integer or list | every category | The categories of the bodies that the grabber takes with a ray. |

```lua
local hand = world:addGrabber()

-- The point of the view under the pointer, from -1 to 1, comes from the camera of the app.
function Scene:update()
    local ray = m.ray3dFromView(viewProjection, pointer)
    if input.mousePressed() then
        hand:grab(ray)
    elseif input.mouseReleased() then
        hand:release()
    end
    if hand.holding then
        hand:moveTo(ray:at((hand.handle - ray.origin):length()))
    end
end
```

### grabber:grab(ray)

Takes the first body that the `Ray3D` hits when that body is dynamic, holds it by the point it hit, aims at that point and returns `true`, or returns `false`. The call `grabber:grab(body, point)` takes a body by a point instead, and a body that is not a live dynamic body of the world raises `A 3D grabber takes a live dynamic body of its world.`. The point may lie outside the body, such as the end of a pole that nobody sees, and follows as calmly there. Only hundreds of meters beside a body as thin as a rod of 2 cm radius do the 32 bits of the numbers of a step let the point shake.

```lua
local took = hand:grab(ray)
```

### grabber:moveTo(target)

Moves the point that the held body is pulled toward.

```lua
hand:moveTo({0, 2, 0})
```

### grabber:release()

Lets go of the body.

```lua
hand:release()
```

### grabber:destroy()

Stops the grabber at once and lets go of the body. Destroying a destroyed grabber does nothing.

```lua
hand:destroy()
```

### Grabber3D properties

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `holding` | boolean | read | Whether the grabber holds a body. |
| `body` | Body3D or nil | read | The body it holds. |
| `handle` | Vec3 | read | The point of the body that it pulls, in the world. |
| `target` | Vec3 | read | The point it pulls toward. |
| `strength`, `spring` and `mask` | | read and write | The options of the same names. A read of `spring` returns a copy, and a table that lacks a key keeps the value of the grabber. |
| `valid` | boolean | read | Whether the grabber and its world live. |

## SoundOcclusion3D

A `SoundOcclusion3D`, named `haylen.SoundOcclusion3D` in messages, sets the [occlusion](audio.md#voiceocclusion) of the voices of `haylen.audio` from the bodies of its world, in C++ after every step. The function `world:addSoundOcclusion` makes one. For each voice it follows, it casts five rays in one batch from the listener: one to the voice and four to points `spread` meters around it, across the line from the listener. The share of the rays that hit a body moves toward its new value over about `smoothing` seconds, and the occlusion of the voice becomes that share times `direct` and times `reverb`. A voice that ends leaves on its own, and a voice that leaves, or that the occlusion follows when it is destroyed, hears no obstacle again. Its world keeps it until it is destroyed or the world ends. Every member but `valid` and `destroy` raises `The 3D physics world of the sound occlusion was destroyed.` once its world is gone. The [spatial audio guide](../audio/spatial.md#occlusion-from-physics) shows where it fits.

### world:addSoundOcclusion(options)

Makes an occlusion of the world for the mixer of the app. The table `options` is optional, and an unknown key raises `Unknown option "<key>".`.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `direct` | number | `1` | The direct occlusion of a voice that every ray finds blocked, from `0` to `1`. |
| `reverb` | number | `0.5` | The reverb occlusion of a voice that every ray finds blocked, from `0` to `1`. |
| `spread` | number | `0.25` | How far from the voice the four side rays aim, in meters. |
| `smoothing` | number | `0.1` | About how many seconds a change of the blocked share takes, or `0` to follow each step at once. |
| `mask`, `sensors` and `ignore` | | | The bodies that the rays hit, as the [filter of the queries](#queries) takes them, such as the body of the player and the bodies that make the sounds in `ignore`. |

A `direct` or `reverb` out of range raises `A 3D sound occlusion needs a "direct" and a "reverb" from 0 to 1.`, a negative `spread` raises `A 3D sound occlusion needs a "spread" of 0 meters or more.`, and a negative `smoothing` raises `A 3D sound occlusion needs a "smoothing" of 0 seconds or more.`.

```lua
local assets = require('haylen.assets')
local audio = require('haylen.audio')

local occlusion = world:addSoundOcclusion({direct = 0.9, reverb = 0.4, smoothing = 0.15, ignore = {player}})
local generator = audio.play(assets.load('sfx/generator.ogg'), {loop = true, position = {6, 0.5, -10}})
occlusion:add(generator)
```

### occlusion:add(voice)

Follows a voice that plays in the world of a 3D scene. Following a voice twice does nothing. Another voice raises `A 3D sound occlusion follows only a voice that plays in the world of a 3D scene. Give the voice a "position" with a "z".`.

```lua
occlusion:add(audio.play(assets.load('sfx/drip.ogg'), {loop = true, position = {-2, 1, -8}}))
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

### SoundOcclusion3D properties

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `count` | integer | read | The voices that it follows. |
| `direct`, `reverb`, `spread` and `smoothing` | number | read and write | The options of the same names. |
| `mask`, `sensors` and `ignore` | | read and write | The filter of the rays. |
| `valid` | boolean | read | Whether the occlusion and its world live. |

## Fracture3D

A `Fracture3D`, named `haylen.Fracture3D` in messages, breaks dynamic bodies into pieces when a hit carries enough energy, in C++ after every step. The function `world:addFracture` makes one. The energy of a hit is the kinetic energy of the speed at which the two bodies close in, for their two masses together, or for the mass of the body alone against a static or kinematic body. A body breaks into the pieces that it was given, such as those that [`haylen app bake fracture`](../reference/commands.md#app-bake-fracture) wrote into a glTF file, or into convex pieces cut by planes through the point of the hit. The pieces take the place, the velocity and the spin of the body, its mass by their volume, its damping, `gravityScale`, `motionQuality`, motion locks, friction, filter and its events besides those of hits, and the body is destroyed. The pieces of a sensor are sensors, those of a body that is off are off, and those of a body that never sleeps never sleep. A hit counts while both of its bodies live, so a projectile that a hook of the step or an event of a node destroys before the fracture looks at it breaks nothing. The fracture keeps at most `maxPieces` pieces, destroying the oldest first, and destroys each piece once it lived `pieceLifetime` seconds. Its world keeps it until it is destroyed or the world ends. Every member but `valid` and `destroy` raises `The 3D physics world of the fracture was destroyed.` once its world is gone. The [guide](../3d/physics.md#fracture) explains when to bake the pieces and when to cut them.

A piece is a table `{shape, position, rotation}`: a solid `CollisionShape3D` and its place and rotation in the space of its body. The shape of a piece gives the triangles that draw it with `shape:triangles()`.

### world:addFracture(options)

Makes a fracture of the world. The table `options` is optional, and an unknown key raises `Unknown option "<key>".`.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `maxPieces` | integer | `256` | The most pieces at once. A break that passes it destroys the oldest pieces. |
| `pieceLifetime` | number | `10` | The seconds that a piece lives, or `math.huge` to keep the pieces until `maxPieces` needs room. |
| `seed` | integer | `1` | The seed of the cuts, so the same breaks in the same order cut the same pieces. |
| `minPieceSize` | number | `0.05` | The thinnest piece in meters, across each of its faces. A cut that would leave a thinner piece is not made. A body thinner than this, such as a pane of glass, breaks into pieces as thick as itself. |

```lua
local fracture = world:addFracture({maxPieces = 128, pieceLifetime = 8})
fracture:add(vase, {energy = 40, cuts = 3})
```

### fracture:add(body, options)

Makes a dynamic body breakable, replacing what it had, and turns on its hits so the world reports them. The table `options` is optional. A body without `pieces` breaks into cut pieces, which takes a solid convex shape, a sphere, a box, a capsule, a cylinder, their tapered forms or a convex hull, and any other shape raises `A body breaks into cut pieces only with a solid convex shape, and a shape of the kind "<kind>" is not one. Give the body its pieces, such as those of "haylen app bake fracture".`. A body that is not a live dynamic body of the world raises `A 3D fracture breaks live dynamic bodies of its own world.`.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `energy` | number | `200` | The energy of one hit in joules that breaks the body. A crate of 20 kilograms that lands at 5 meters per second carries 250 joules. |
| `cuts` | integer | `3` | The planes through the point of the hit that cut the body, from 1 to 8, which make up to two pieces for each plane. |
| `pieces` | list | none | The pieces of the body, such as those of `physics3d.piecesFromGltf` or `physics3d.splitVoronoi`. |

```lua
local gltf = require('haylen.gltf')
local physics3d = require('haylen.physics3d')

local document = gltf.read('models/statue.glb')
local statue = document.nodes[4]
fracture:add(body, {energy = 900, pieces = physics3d.piecesFromGltf(document, statue)})
```

### fracture:remove(body)

Makes a body unbreakable again.

```lua
fracture:remove(vase)
```

### fracture:contains(body)

Returns whether the body is breakable by this fracture.

```lua
print(fracture:contains(vase))
```

### fracture:shatter(body, point)

Breaks a breakable body at once at a point of the world, such as where a bullet struck, and returns the list of its pieces. The break joins `breaks` until the next step. A body that the fracture does not hold raises `A 3D fracture shatters only the live bodies that it holds.`.

```lua
local hit = world:raycast(ray)
if hit and fracture:contains(hit.body) then
    fracture:shatter(hit.body, hit.point)
end
```

### fracture:destroy()

Stops the fracture at once. The bodies and the pieces stay in the world. Destroying a destroyed fracture does nothing.

```lua
fracture:destroy()
```

### Fracture3D properties

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `breaks` | list | read | The bodies that broke in the last step, each `{body, pieces, point, energy}`: the destroyed body, the list of the bodies of its pieces, the point of the hit and its energy in joules, which is `0` for a body that `shatter` broke. |
| `pieceCount` | integer | read | The pieces that live now. |
| `maxPieces`, `pieceLifetime` and `minPieceSize` | | read and write | The options of the same names. |
| `valid` | boolean | read | Whether the fracture and its world live. |

```lua
-- The function meshOf of the app makes a Mesh3D of the triangles of a shape.
for _, broken in ipairs(fracture.breaks) do
    for _, piece in ipairs(broken.pieces) do
        shown[#shown + 1] = {body = piece, instance = view:add({mesh = meshOf(piece.shape), material = stone})}
    end
end
```

### physics3d.cutShape(shape, point, options)

Cuts a solid convex shape by planes through a point of its space and returns the list of the convex pieces, each centered on its own middle, which together fill the shape. The table `options` is optional and takes `cuts`, `seed` and `minPieceSize`, as `fracture:add` and `world:addFracture` describe them.

```lua
local pieces = physics3d.cutShape(physics3d.newBox({1, 1, 1}), {0, 0.2, 0}, {cuts = 2})
```

### physics3d.splitVoronoi(shape, count, options)

Splits a solid convex shape into the cells of `count` random points inside it, from 2 to 256, each the part of the shape nearer its point than any other, as stone and glass break, and returns the list of the pieces. A cell thinner than `minPieceSize` gives no piece. The table `options` is optional and takes `seed` and `minPieceSize`.

```lua
local shards = physics3d.splitVoronoi(physics3d.newBox({1, 2, 0.1}), 12, {seed = 4})
fracture:add(pane, {energy = 20, pieces = shards})
```

### physics3d.piecesFromGltf(document, node, options)

Returns the pieces of a node of a glTF `GltfDocument3D` that `haylen app bake fracture` wrote into the file, as convex hulls of their meshes, made with the selected backend unless the `backend` of the table `options`, which is optional, names another. A file without pieces of the node raises `The glTF file "<file>" holds no pieces of the node <index>. Bake them with "haylen app bake fracture".`.

```lua
local pieces = physics3d.piecesFromGltf(document, document.nodes[4])
```

## Character3D

A `Character3D`, named `haylen.Character3D` in messages, is a character that its world moves by its velocity before every step, in C++, through the collision of its shape instead of the solver. It stands still on slopes it can climb and walks up them at the full speed of its sideways velocity, slides down steeper ones, steps up stairs, sticks to the floor as it walks down, rides moving platforms with their velocity and pushes the bodies it walks into with its strength, and characters of one world block each other. Its `body` is a kinematic body of the world that moves with it, so bodies land on it and queries find it, unless `innerShape = false` makes it without one. The [guide](../3d/physics.md#characters) explains how to move one. Its world keeps it until it is destroyed or the world ends. Two values of the same character compare equal with `==`. Every member but `valid` and `destroy` raises `The 3D character was destroyed.` once it is gone, and `The 3D physics world of the character was destroyed.` once its world is gone.

### world:addCharacter(options)

Makes a character of the world. The table `options` needs `shape`, and an unknown key raises `Unknown option "<key>".`. Without a shape it raises `A 3D character needs the option "shape", such as "physics3d.newCapsule(1.8, 0.3)".`.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `shape` | CollisionShape3D | required | The shape, which needs a volume. A compound that lifts a capsule by half its height puts the feet of the character at its position. |
| `position`, `rotation` | Vec3, Quat | the origin, no turn | Where the character starts. |
| `up` | Vec3 | `{0, 1, 0}` | The up direction, a unit vector. |
| `maxSlopeAngle` | number | 50 degrees in radians | The steepest slope the character walks up. |
| `stepHeight` | number | `0.4` | How high a stair the character steps onto, in meters, 0 for none. |
| `floorDistance` | number | `0.5` | How far down the character sticks to the floor as it walks down slopes and stairs, 0 for none. |
| `mass`, `strength` | number | `70`, `100` | The mass in kilograms and the force in newtons with which the character pushes bodies. |
| `padding` | number | `0.02` | How far the character keeps from the geometry, which stays as the character was made. |
| `recoverySpeed` | number | `1` | The share of an overlap that a step resolves, from 0 to 1. |
| `predictiveDistance` | number | `0.1` | How far outside its shape the character looks for contacts, which stays as the character was made. |
| `gravity` | boolean | `true` | Whether the gravity of the world pulls the character while nothing holds it. |
| `category` | string, integer or list | the first category | The categories of the body of the character. |
| `mask` | string, integer or list | every category | The categories of the bodies the character and its body collide with. |
| `innerShape` | CollisionShape3D or `false` | the shape of the character | The shape of the body of the character, or `false` for a character without a body. |
| `enabled` | boolean | `true` | Whether the character moves in the steps. |

- An up direction of another length raises `The "up" direction of a 3D character must be a vector of length one.`.
- A slope past a quarter turn raises `The "maxSlopeAngle" of a 3D character must be an angle from 0 to a quarter turn, in radians.`.
- A shape without a volume raises `A 3D character needs a shape with a volume, and a <kind> has none. Give it a capsule or a compound of convex shapes.`.
- An `innerShape` of `true` raises `The option "innerShape" of a 3D character takes a shape, or false for a character without a body.`.
- A world that holds `maxBodies` bodies already raises `The 3D physics world holds "maxBodies" bodies already.` with what to do, unless the character has no body.

```lua
local standing = physics3d.newCompound({{shape = physics3d.newCapsule(1.8, 0.3), position = {0, 0.9, 0}}})
local hero = world:addCharacter({shape = standing, position = {0, 0, 0}, mask = {'ground', 'props'}})

function Scene:fixedUpdate(seconds)
    local x, y = input.vector('move')
    hero.velocity = {x * 4, hero.velocity.y, y * 4}
    if hero.onGround and input.pressed('jump') then
        hero.velocity = {x * 4, 5, y * 4}
    end
    self.world:step(seconds)
end
```

### character:switchShape(shape)

Switches to another shape unless the new shape overlaps the geometry around the character, and returns whether it switched, so a character that crouched under a low ceiling stays crouched until it walks out from under it.

```lua
if input.released('crouch') and not hero:switchShape(standing) then
    hint:show('No room to stand up.')
end
```

### character:ground()

Returns where the character stands, `{state, position, normal, velocity, body}`: the state `'onGround'`, `'onSteepGround'`, `'notSupported'` or `'inAir'`, the point it touches, the normal of the ground, the velocity of the ground at that point and the body it stands on, or `nil`.

```lua
local ground = hero:ground()
if ground.state == 'onSteepGround' then
    hero.velocity = hero.velocity + ground.normal * 2
end
```

### character:update(seconds)

Moves the character now, as the step does, which suits a character that a step hook moves twice.

```lua
hero:update(1 / 120)
```

### character:destroy()

Stops the character at once. Destroying a destroyed character does nothing.

```lua
hero:destroy()
```

### Character3D properties

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `velocity` | Vec3 | read and write | The velocity of the character itself, without that of the ground it rides. The character adds gravity to it while nothing holds it, and a move keeps the share of it that the geometry let through, so a wall takes the part toward it and a ceiling ends a jump, while a dynamic body that it pushes takes nothing. |
| `position`, `rotation` | Vec3, Quat | read and write | Where the character stands. Writing teleports it. |
| `onGround` | boolean | read | Whether the character stands on ground it can climb. |
| `shape` | CollisionShape3D | read | The shape, which `switchShape` changes. |
| `body` | Body3D or nil | read | The body of the character, a kinematic body that moves with it and switches with its shape unless `innerShape` named one, or `nil` for a character without one. Its category, mask, events and data change through it, while destroying it or changing its type or shape raises `The body of a 3D character belongs to the character. Change it through the character.`. |
| `up`, `maxSlopeAngle`, `stepHeight`, `floorDistance`, `mass`, `strength`, `recoverySpeed`, `gravity`, `mask` and `enabled` | | read and write | The options of the same names. Writing `mask` gives it to the body of the character too. |
| `padding`, `predictiveDistance` | number | read | The options of the same names. |
| `valid` | boolean | read | Whether the character and its world live. |

## RigidCharacter3D

A `RigidCharacter3D`, named `haylen.RigidCharacter3D` in messages, is a character that is a dynamic body of its world with its rotation locked, so the solver moves it: gravity pulls it, bodies push it and it pushes them by its mass. After every step it finds the ground it stands on, as a [`Character3D`](#character3d) does, and its members read like those of a `Character3D`. It neither walks stairs nor sticks to the floor, which a `Character3D` does. The [guide](../3d/physics.md#characters) explains which one suits what. Its world keeps it until it is destroyed or the world ends. Two values of the same character compare equal with `==`. Every member but `valid` and `destroy` raises `The 3D rigid character was destroyed.` once it is gone, and `The 3D physics world of the rigid character was destroyed.` once its world is gone.

### world:addRigidCharacter(options)

Makes a rigid character of the world. The table `options` needs `shape`, and an unknown key raises `Unknown option "<key>".`. Without a shape it raises `A 3D rigid character needs the option "shape", such as "physics3d.newCapsule(1.8, 0.3)".`.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `shape` | CollisionShape3D | required | The shape, which needs a volume. A compound that lifts a capsule by half its height puts the feet of the character at its position. |
| `position`, `rotation` | Vec3, Quat | the origin, no turn | Where the character starts. |
| `up` | Vec3 | `{0, 1, 0}` | The up direction, a unit vector. |
| `maxSlopeAngle` | number | 50 degrees in radians | The steepest slope the character stands on. |
| `mass`, `friction`, `gravityScale` | number | `70`, `0.2`, `1` | The mass in kilograms, the friction and the gravity scale of its body. The body combines its friction by the rule `minimum`, so ground that grips more never slows its walk more, while it still slides on ice. |
| `category`, `mask` | string, integer or list | the first category, every category | The categories of its body and of the bodies it collides with. |

- A mass of zero or past the masses that a step holds, or a friction or gravity scale that is negative, raises `The mass of a 3D rigid character must be a number from 1e-9 to 1e15 kilograms, and its friction and gravity scale finite numbers of zero or more.`.
- The up direction, the slope and the shape raise the sentences of [`world:addCharacter`](#worldaddcharacteroptions).

```lua
local crate = world:addRigidCharacter({shape = standing, position = {0, 1, 0}, mass = 80})

function Scene:fixedUpdate(seconds)
    local x, y = input.vector('move')
    crate.velocity = {x * 4, crate.velocity.y, y * 4}
    self.world:step(seconds)
end
```

### rigidCharacter:switchShape(shape)

Switches to another shape unless the new shape overlaps the geometry around the character, and returns whether it switched, as [`character:switchShape`](#characterswitchshapeshape) does.

### rigidCharacter:ground()

Returns where the character stands, the table of [`character:ground`](#characterground), as the last step left it.

### rigidCharacter:destroy()

Takes the body of the character out of the world at once. Destroying a destroyed character does nothing.

### RigidCharacter3D properties

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `velocity` | Vec3 | read and write | The velocity of its body, which gravity and contacts change in every step, so an app that walks it keeps the vertical part that gravity gave it. |
| `position`, `rotation` | Vec3, Quat | read and write | Where the character stands. Writing teleports it. |
| `onGround` | boolean | read | Whether the character stands on ground it can climb. |
| `shape` | CollisionShape3D | read | The shape, which `switchShape` changes. |
| `body` | Body3D | read | Its dynamic body, whose mass, friction, gravity scale, category, mask, events and data change through it, while destroying it or changing its type or shape raises `The body of a 3D character belongs to the character. Change it through the character.`. |
| `up`, `maxSlopeAngle` | | read and write | The options of the same names. |
| `valid` | boolean | read | Whether the character and its world live. |

## WheeledVehicle3D

A `WheeledVehicle3D`, named `haylen.WheeledVehicle3D` in messages, is a car or a motorcycle: a dynamic body, its chassis, held up by wheels that cast down to the ground in every step, driven by an engine through a gearbox and differentials, steered by wheels that turn toward the steering at a speed and less far as it goes faster, and kept from rolling by anti-roll bars. Its world drives it before every step, in C++. The [guide](../3d/physics.md#vehicles) explains how its parts work together. Its world keeps it until it is destroyed or the world ends. Two values of the same vehicle compare equal with `==`. Every member but `valid` and `destroy` raises `The 3D vehicle was destroyed.` once it is gone, and `The 3D physics world of the vehicle was destroyed.` once its world is gone.

### world:addWheeledVehicle(options)

Makes a vehicle of the world with its chassis. The table `options` needs `shape`, `wheels` and `differentials`, and an unknown key in it or in its tables raises `Unknown option "<key>".`. Directions and positions are in the space of the chassis, which faces negative `z` and has `y` up unless `forward` and `up` say otherwise.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `shape` | CollisionShape3D | required | The shape of the chassis, which needs a volume. |
| `position`, `rotation` | Vec3, Quat | the origin, no turn | Where the vehicle starts. |
| `mass` | number | `1500` | The mass of the chassis in kilograms. |
| `centerOfMass` | Vec3 | the center of the shape | The center of mass of the chassis, which a car keeps low. |
| `category`, `mask` | string, integer or list | the first category, every category | The categories of the chassis and of the bodies that it and its wheels collide with. |
| `up`, `forward` | Vec3 | `{0, 1, 0}`, `{0, 0, -1}` | The up and forward directions of the chassis, unit vectors. |
| `maxPitchRollAngle` | number | pi | How far the chassis may pitch or roll, in radians, pi for no limit. |
| `wheels` | list | required | The wheels, as the next table lists. |
| `engine` | table | | `maxTorque` in newton meters, `500`, `minRPM` and `maxRPM`, `1000` and `6000`, `inertia`, `0.5`, and `angularDamping`, `0.2`. |
| `gearbox` | table | | `mode`, `'automatic'` or `'manual'`, `gearRatios`, `{2.66, 1.78, 1.3, 1, 0.74}`, `reverseGearRatios`, `{-2.9}`, `switchTime`, `0.5`, `clutchReleaseTime`, `0.3`, `switchLatency`, `0.5`, `shiftUpRPM` and `shiftDownRPM`, `4000` and `2000`, and `clutchStrength`, `10`. |
| `differentials` | list | required | At least one table of `leftWheel` and `rightWheel`, the places of two wheels in `wheels`, or `false` on one side for a differential of one wheel, which takes all the torque, `ratio`, above zero, `3.42`, `leftRightSplit`, the share of torque that goes left, from 0 to 1, `0.5`, `limitedSlipRatio`, above 1, `1.4`, and `engineTorqueRatio`, the share of the engine it takes, `1`. The shares of all the differentials add up to 1, such as `0.5` on each axle of a car that drives all four wheels. |
| `differentialLimitedSlipRatio` | number | `1.4` | How much faster one differential may spin than the others before they lock, above 1. |
| `antiRollBars` | list | none | Tables of `leftWheel`, `rightWheel` and `stiffness` in newtons per meter, of zero or more, `20000`. A bar pushes each of its wheels with its stiffness times the difference between the lengths of their suspensions, so a car of 1500 kilograms rolls about half as much with the default bars as without them. |
| `lean` | table | none | Makes a motorcycle of two wheels, the front wheel first, with `maxAngle`, 45 degrees in radians, `springConstant`, `5000`, and `springDamping`, `1000`. |
| `steeringSpeed` | number | `1.5` | How fast the steered wheels turn toward the steering of `right`, in radians per second, above zero. |
| `highSpeedLock`, `highSpeed` | number | `0.3`, `25` | The share of its `maxSteerAngle` that a wheel still steers at the speed `highSpeed` in meters per second and above, from 0 to 1, so the lock shrinks in a straight line from the whole angle at rest. A share of 1 keeps the whole lock at any speed. |
| `tractionControl` | number | `1` | How much the vehicle holds back the power of a driven wheel before its tire breaks away, a share from 0, off, to 1, whole. At 1 a wheel spins no faster than its tire grips and keeps the grip that a turn takes from it sideways. At a smaller share the tire slips up to one over the share times as far, so `0.5` lets it slip twice as far and `0.2` lets the rear of a powerful car drift. It never brakes the vehicle, and tracks have none. |

Each wheel takes these keys:

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `position` | Vec3 | the origin | Where its suspension starts on the chassis. |
| `suspensionDirection`, `steeringAxis`, `up`, `forward` | Vec3 | `{0, -1, 0}`, `{0, 1, 0}`, `{0, 1, 0}`, `{0, 0, -1}` | How the suspension travels, the axis it steers around, and its up and forward. |
| `suspensionMinLength`, `suspensionMaxLength` | number | `0.3`, `0.5` | How far the suspension travels, in meters. |
| `suspensionFrequency`, `suspensionDamping` | number | `1.5`, `0.5` | The spring of the suspension in hertz, above zero, and its damping ratio. |
| `radius`, `width` | number | `0.3`, `0.1` | The size of the wheel in meters. |
| `maxSteerAngle` | number | 35 degrees in radians | How far the wheel steers at rest, from 0 for a wheel that does not steer to a quarter turn. |
| `maxBrakeTorque`, `maxHandBrakeTorque` | number | `1500`, `4000` | The most the brake and the hand brake hold the wheel, in newton meters. |
| `longitudinalFriction` | list | `{{0, 0}, {0.06, 1.2}, {0.2, 1}}` | The friction of the tire along the wheel, a curve of `{slip, friction}` points or `Vec2` values over the slip ratio, 0 while the tire rolls with the ground and 1 when it slides locked. |
| `lateralFriction` | list | `{{0, 0}, {0.05, 1.2}, {0.35, 1}}` | The friction of the tire across the wheel, a curve of `{slip, friction}` points over the slip angle in radians. |

The points of a friction curve join with straight lines, and the curve stays flat past its first and last points. The defaults are a road tire, which peaks at 1.2 just past a small slip and slides at 1. The friction of the ground combines with the curve, and the tire pushes the ground with at most the peak of each friction times its load, both pushes together within the ellipse of the two peaks: what drives or brakes the wheel takes its share first, and the grip across the wheel keeps what is left, as the [guide](../3d/physics.md#tires) explains.

- No wheels raise `A 3D vehicle needs at least one wheel.`, and a missing list raises `A 3D vehicle needs the option "wheels", a list of wheel tables such as {position = {0.8, -0.2, -1.4}}.`.
- A wheel whose position is not finite, whose directions are zero, whose `up` and `forward` lie along one line, whose radius or `suspensionFrequency` is not above zero, whose `suspensionMaxLength` is below its `suspensionMinLength` or whose sizes or `suspensionDamping` are negative raises `The wheels of a 3D vehicle need finite positions, directions that are not zero, an "up" and a "forward" that do not lie along one line, a radius and a "suspensionFrequency" above zero, a "suspensionMaxLength" of at least the "suspensionMinLength" and sizes and a "suspensionDamping" of zero or more.`, and negative brakes or a steering past a quarter turn raise `The "maxBrakeTorque" and "maxHandBrakeTorque" of the wheels of a 3D vehicle must be finite numbers of zero or more, and their "maxSteerAngle" an angle from 0 to a quarter turn, in radians.`.
- An engine or a gearbox out of range raises `The engine of a 3D vehicle needs a "maxTorque", an "inertia" and an "angularDamping" of zero or more and a "minRPM" above zero and below its "maxRPM".`, `The gearbox of a 3D vehicle needs at least one gear with a ratio above zero, and reverse gears with ratios below zero.` or `The gearbox of a 3D vehicle needs times of zero or more, a "clutchStrength" above zero and a "shiftDownRPM" above zero and below its "shiftUpRPM", which an automatic gearbox keeps below the "maxRPM" of the engine.`.
- A differential or an anti-roll bar of a wheel that is not in the list, or of the same wheel twice, raises `The differentials and anti-roll bars of a 3D vehicle name two different wheels, or a differential one wheel, by their places in the list of wheels.`.
- No differential, a differential out of range or shares of the engine that do not add up to 1 raise `A 3D vehicle needs at least one differential, each with a "ratio" above zero, a "leftRightSplit" from 0 to 1, a "limitedSlipRatio" above 1 and an "engineTorqueRatio" of zero or more, and the "engineTorqueRatio" values of its differentials, their shares of the engine, must add up to 1.`, and a `differentialLimitedSlipRatio` of 1 or less raises `The "differentialLimitedSlipRatio" of a 3D vehicle must be a number above 1.`.
- An anti-roll bar with a negative stiffness raises `The anti-roll bars of a 3D vehicle need a "stiffness" of zero or more.`.
- A `steeringSpeed` or `highSpeed` that is not above zero, or a `highSpeedLock` outside 0 to 1, raises `The "steeringSpeed" and "highSpeed" of a 3D vehicle must be finite numbers above zero, and its "highSpeedLock" a share from 0 to 1.`.
- A `tractionControl` outside 0 to 1 raises `The "tractionControl" of a 3D vehicle must be a share from 0, off, to 1, whole.`.
- A friction curve without points, with a slip or a friction below zero, or whose slips do not grow from each point to the next raises `The "longitudinalFriction" and "lateralFriction" of a wheel of a 3D vehicle are curves of at least one point, each a slip and a friction of zero or more, whose slips grow from each point to the next.`.
- A motorcycle of another number of wheels raises `A 3D motorcycle needs two wheels, the front wheel first.`, and a `lean` out of range raises `The "lean" of a 3D motorcycle needs a "maxAngle" from 0 to a quarter turn, in radians, and a "springConstant" and a "springDamping" of zero or more.`.
- A `maxPitchRollAngle` below 0 or past half a turn raises `The "maxPitchRollAngle" of a 3D vehicle must be an angle from 0 to half a turn, in radians, where half a turn is no limit.`.
- A world that holds `maxBodies` bodies already raises `The 3D physics world holds "maxBodies" bodies already.` with what to do.

```lua
local bike = world:addWheeledVehicle({
    shape = physics3d.newBox({0.4, 0.6, 1.6}),
    mass = 240,
    centerOfMass = {0, -0.3, 0},
    wheels = {{position = {0, -0.3, -0.75}, maxSteerAngle = 0.5}, {position = {0, -0.3, 0.75}, maxSteerAngle = 0}},
    differentials = {{leftWheel = false, rightWheel = 2}},
    engine = {maxTorque = 150},
    lean = {},
})
```

### vehicle:wheel(index)

Returns the state of the wheel at the place `index` after the last step: `position` and `rotation`, where its model goes, with its axle along `x`, `contact`, whether it touches the ground, `ground`, the body it touches or `nil`, `contactPoint` and `contactNormal`, `suspensionLength` in meters, `angularVelocity` in radians per second, `steerAngle` in radians around the up axis of the chassis, above `0` for a wheel turned to the left, and `longitudinalSlip` and `lateralSlip`, how much its tire slips on the ground along and across its direction as the step left it, the slip ratio and the slip angle in radians of the [tires](../3d/physics.md#tires). Both stay near `0` while the tire holds. A road tire slides past a slip ratio of `0.06` or a slip angle of `0.05`, and a locked wheel reads a slip ratio of `1`. A wheel that passes the ground slower than 0.1 meters per second counts its slips from that speed, so a parked car reads none. An index outside the vehicle raises a bad argument error with `the wheel index is outside the vehicle`.

```lua
for index = 1, car.wheelCount do
    local wheel = car:wheel(index)
    local model = wheelNodes[index]
    model.worldPosition, model.worldRotation = wheel.position, wheel.rotation
end
```

### vehicle:destroy()

Takes the vehicle and its chassis out of the world at once. Destroying a destroyed vehicle does nothing.

### WheeledVehicle3D properties

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `forward`, `right` | number | read and write | The throttle and the steering, from -1 to 1. A throttle below 0 reverses an automatic gearbox. A throttle and every change of the input wake the vehicle, while the same brake or steering again leaves a parked one asleep. |
| `brake`, `handBrake` | number | read and write | The brake and the hand brake, from 0 to 1. A value out of range raises `The "forward" and "right" inputs of a 3D vehicle go from -1 to 1, and its "brake" and "handBrake" from 0 to 1.`. |
| `steering` | number | read | The steering that the wheels follow now, from -1 to 1 of their `maxSteerAngle`, which turns toward `right` at the `steeringSpeed` and stays within the lock of the speed. |
| `rpm` | number | read | The revolutions per minute of the engine. |
| `gear` | integer | read and write | The gear, above 0 forward, below 0 reverse and 0 for neutral. Writing shifts, and a gear that the gearbox lacks raises `The gearbox of the 3D vehicle has no such gear.`. |
| `wheelCount` | integer | read | The number of wheels. |
| `body` | Body3D | read | The chassis, whose events, data, friction and filters change through it, while destroying it or changing its type or shape raises `The body of a 3D vehicle belongs to the vehicle. Change it through the vehicle.`. |
| `valid` | boolean | read | Whether the vehicle and its world live. |

## TrackedVehicle3D

A `TrackedVehicle3D`, named `haylen.TrackedVehicle3D` in messages, is a vehicle on two tracks, such as a tank or a bulldozer: a dynamic body, its chassis, held up by the wheels of its tracks, which cast down to the ground in every step, and driven by an engine through a gearbox into the driven wheel of each track. Its world drives it before every step, in C++. The [guide](../3d/physics.md#vehicles) explains how it steers. Its world keeps it until it is destroyed or the world ends. Two values of the same vehicle compare equal with `==`. Every member but `valid` and `destroy` raises `The 3D vehicle was destroyed.` once it is gone, and `The 3D physics world of the vehicle was destroyed.` once its world is gone.

### world:addTrackedVehicle(options)

Makes a tracked vehicle of the world with its chassis. The table `options` needs `shape`, `wheels`, `leftTrack` and `rightTrack`, and an unknown key in it or in its tables raises `Unknown option "<key>".`. Directions and positions are in the space of the chassis, which faces negative `z` and has `y` up unless `forward` and `up` say otherwise, so its left side is at negative `x`.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `shape` | CollisionShape3D | required | The shape of the chassis, which needs a volume. |
| `position`, `rotation` | Vec3, Quat | the origin, no turn | Where the vehicle starts. |
| `mass` | number | `4000` | The mass of the chassis in kilograms. |
| `centerOfMass` | Vec3 | the center of the shape | The center of mass of the chassis. |
| `category`, `mask` | string, integer or list | the first category, every category | The categories of the chassis and of the bodies that it and its wheels collide with. |
| `up`, `forward` | Vec3 | `{0, 1, 0}`, `{0, 0, -1}` | The up and forward directions of the chassis, unit vectors. |
| `maxPitchRollAngle` | number | pi | How far the chassis may pitch or roll, in radians, pi for no limit. |
| `wheels` | list | required | The wheels of both tracks, as the next table lists. |
| `leftTrack`, `rightTrack` | table | required | The tracks, as the table after it lists. Every wheel belongs to one track. |
| `engine` | table | | `maxTorque` in newton meters, `500`, `minRPM` and `maxRPM`, `500` and `4000`, `inertia`, `0.5`, and `angularDamping`, `0.2`. |
| `gearbox` | table | | `mode`, `'automatic'` or `'manual'`, `gearRatios`, `{4, 3, 2, 1}`, `reverseGearRatios`, `{-4, -3}`, `switchTime`, `0.5`, `clutchReleaseTime`, `0.3`, `switchLatency`, `0.5`, `shiftUpRPM` and `shiftDownRPM`, `3500` and `1000`, and `clutchStrength`, `10`. |

Each wheel takes these keys:

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `position` | Vec3 | the origin | Where its suspension starts on the chassis. |
| `suspensionDirection`, `up`, `forward` | Vec3 | `{0, -1, 0}`, `{0, 1, 0}`, `{0, 0, -1}` | How the suspension travels, and the up and forward of the wheel. |
| `suspensionMinLength`, `suspensionMaxLength` | number | `0.3`, `0.5` | How far the suspension travels, in meters. |
| `suspensionFrequency`, `suspensionDamping` | number | `1`, `0.5` | The spring of the suspension in hertz, above zero, and its damping ratio. |
| `radius`, `width` | number | `0.3`, `0.1` | The size of the wheel in meters. |
| `longitudinalFriction`, `lateralFriction` | number | `4`, `1` | How well the track grips the ground under the wheel along and across the direction of the vehicle. The links of a track slide sideways, which is how a tracked vehicle turns, so a higher `lateralFriction` turns it slower. |

Each track takes these keys:

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `wheels` | list | required | The places of the wheels of the track in `wheels`, counted from 1. |
| `drivenWheel` | integer | required | The place of the wheel that the engine turns, one of the wheels of the track. |
| `inertia` | number | `10` | The inertia of the track and its wheels as seen on the driven wheel, in kilograms times square meters. |
| `angularDamping` | number | `0.5` | How fast the track slows by itself. |
| `maxBrakeTorque` | number | `15000` | The most the brake holds the driven wheel, in newton meters. |
| `differentialRatio` | number | `6` | The ratio between the gearbox and the driven wheel. |

- A missing track, or one without `wheels` or `drivenWheel`, raises `A 3D tracked vehicle needs the options "leftTrack" and "rightTrack", tables of "wheels", the places of the wheels of the track in the list of wheels, and "drivenWheel", the place of the wheel that the engine turns, such as {wheels = {1, 2, 3}, drivenWheel = 3}.`.
- A track without wheels, with a wheel outside the list or whose driven wheel is not one of its wheels raises `Each track of a 3D tracked vehicle needs its wheels, by their places in the list of wheels, with its "drivenWheel" among them.`.
- A wheel in no track or in both raises `Every wheel of a 3D tracked vehicle belongs to exactly one of its tracks.`.
- A track whose `inertia` or `differentialRatio` is not above zero, or whose `angularDamping` or `maxBrakeTorque` is negative, raises `The tracks of a 3D tracked vehicle need an "inertia" and a "differentialRatio" above zero and an "angularDamping" and a "maxBrakeTorque" of zero or more.`, and negative friction raises `The "longitudinalFriction" and "lateralFriction" of the wheels of a 3D tracked vehicle must be finite numbers of zero or more.`.
- The shape, the `maxPitchRollAngle`, the wheels, the engine, the gearbox and a full world raise the sentences of [`world:addWheeledVehicle`](#worldaddwheeledvehicleoptions).

```lua
local wheels = {}
for _, x in ipairs({-1.7, 1.7}) do
    for _, z in ipairs({-2.4, -1.2, 0, 1.2, 2.4}) do
        wheels[#wheels + 1] = {position = {x, -0.5, z}}
    end
end

local tank = world:addTrackedVehicle({
    shape = physics3d.newBox({3.4, 1, 6.4}),
    position = {0, 1.2, 0},
    wheels = wheels,
    leftTrack = {wheels = {1, 2, 3, 4, 5}, drivenWheel = 5},
    rightTrack = {wheels = {6, 7, 8, 9, 10}, drivenWheel = 10},
})
```

### tank:wheel(index)

Returns the state of the wheel at the place `index` after the last step, in the table of [`vehicle:wheel`](#vehiclewheelindex). A wheel of a track does not steer and reports no slip of its own, so its `steerAngle`, `longitudinalSlip` and `lateralSlip` stay `0`. An index outside the vehicle raises a bad argument error with `the wheel index is outside the vehicle`.

### tank:destroy()

Takes the vehicle and its chassis out of the world at once. Destroying a destroyed vehicle does nothing.

### TrackedVehicle3D properties

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `forward` | number | read and write | The throttle, from -1 to 1. A throttle below 0 reverses an automatic gearbox. A throttle and a change of the throttle or the brake wake the vehicle, while the same brake again leaves a parked one asleep. |
| `leftRatio`, `rightRatio` | number | read and write | How fast each track runs as a share of the speed the engine gives it, from -1 to 1 but not 0, `1` by default. A ratio below 0 runs the track backward. |
| `brake` | number | read and write | The brake of both tracks, from 0 to 1. A value out of range raises `The "forward" input of a 3D tracked vehicle goes from -1 to 1, its "leftRatio" and "rightRatio" from -1 to 1 without 0, and its "brake" from 0 to 1.`. |
| `rpm` | number | read | The revolutions per minute of the engine. |
| `gear` | integer | read and write | The gear, above 0 forward, below 0 reverse and 0 for neutral. Writing shifts, and a gear that the gearbox lacks raises `The gearbox of the 3D vehicle has no such gear.`. |
| `wheelCount` | integer | read | The number of wheels of both tracks. |
| `body` | Body3D | read | The chassis, which belongs to the vehicle as the chassis of a [`WheeledVehicle3D`](#wheeledvehicle3d) does. |
| `valid` | boolean | read | Whether the vehicle and its world live. |

## Vehicle3D

A `Vehicle3D`, named `haylen.Vehicle3D` in messages, is the handle of the `vehicle3d` component of a [3D node](nodes.md#component), a vehicle whose node is its chassis and whose child nodes with a `vehicleWheel3d` component are its wheels. The component builds a [`WheeledVehicle3D`](#wheeledvehicle3d) or a [`TrackedVehicle3D`](#trackedvehicle3d) in the physics world of the [world](nodes.md#world) of its tree, and after every update of the scene it moves its node to the chassis and poses the children of its wheel nodes, as the [guide](../3d/physics.md#vehicles-made-of-nodes) explains. Two handles compare equal with `==` when they name the same component.

```lua
local world = scene.world(self)
physics3d.world(world)
local tree = nodes3d.tree(world)
local bike = tree:add({name = 'bike', position = m.vec3(0, 1, 0)})
local frame = bike:addComponent('vehicle3d', {size = m.vec3(0.3, 0.5, 1.6), mass = 220, lean = true})
bike:add({name = 'front', position = m.vec3(0, -0.3, -0.7)}):addComponent('vehicleWheel3d', {radius = 0.33, maxSteerAngle = 0.4})
bike:add({name = 'rear', position = m.vec3(0, -0.3, 0.7)}):addComponent('vehicleWheel3d', {radius = 0.33, driven = true})
local ride = physics3d.vehicle(frame)
ride.forward = 0.5
```

### physics3d.vehicle(component)

Returns the `Vehicle3D` of a [`Component`](nodes.md#component) of the type `vehicle3d`. A component of another type raises `A vehicle handle needs a component of the type "vehicle3d".`.

### The vehicle component

The properties of the `vehicle3d` component, which `node:addComponent('vehicle3d', options)` takes and `component:set` changes. A change builds the vehicle again in the next update.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `drive` | string | `'wheels'` | `'wheels'` for a car or a motorcycle, `'tracks'` for a vehicle on two tracks. |
| `size` | Vec3 | `(1.8, 0.6, 4)` | The size of the box of the chassis in meters. |
| `mass` | number | `1500` | The mass of the chassis in kilograms. |
| `centerOfMass` | Vec3 | `(0, -0.3, 0)` | Where the center of mass sits from the middle of the chassis, in meters. |
| `maxTorque` | number | `500` | The most torque of the engine in newton meters. |
| `gearbox` | string | `'automatic'` | The mode of the gearbox, `'automatic'` or `'manual'`. |
| `lean` | boolean | `false` | Whether the vehicle leans into its turns as a motorcycle. |
| `antiRollStiffness` | number | `20000` | The stiffness of the anti-roll bar of each axle in newtons per meter, or `0` for none. |
| `steeringSpeed` | number | `1.5` | How fast the steered wheels turn toward the steering, in radians per second. |
| `tractionControl` | number | `1` | How much a vehicle on wheels holds back the power of a driven wheel before its tire breaks away, a share from 0, off, to 1, whole. |
| `maxPitchRollAngle` | number | `math.pi` | How far the chassis pitches or rolls before the vehicle holds it, in radians. |

A value of another kind raises a sentence that names the property and what it takes, such as `The property "drive" of the "vehicle3d" component takes the name of one of its values.`, and another key raises `The "vehicle3d" component has no property "<key>".`. A vehicle that does not build, such as one on tracks whose wheels name no track, raises `The vehicle of the node "<path>" does not build.` with the reason in the update that builds it, and waits for a change of its properties, its wheels or its world. The vehicle of a node that is off leaves the world, so its handles and its `body` end, and it builds again at rest where its node stands once the node turns on.

### The vehicleWheel3d component

The properties of the `vehicleWheel3d` component of a child of a vehicle node. The wheel hangs from the place of its node, and its suspension reaches down from there.

| Property | Type | Default | Meaning |
| --- | --- | --- | --- |
| `radius`, `width` | number | `0.3`, `0.1` | The size of the wheel in meters. |
| `suspensionMinLength`, `suspensionMaxLength` | number | `0.3`, `0.5` | How short and how long the suspension gets, in meters. |
| `suspensionFrequency`, `suspensionDamping` | number | `1.5`, `0.5` | The stiffness of the spring in hertz and its damping ratio. |
| `maxSteerAngle` | number | `0` | How far the wheel steers in radians, `0` for a wheel that does not steer. |
| `maxBrakeTorque`, `maxHandBrakeTorque` | number | `1500`, `4000` | The torque of the brake and of the hand brake in newton meters. |
| `longitudinalFriction`, `lateralFriction` | list | a road tire | The friction of a tire along and across the wheel, each a curve of `{slip, friction}` points, over the slip ratio along the wheel and the slip angle in radians across it, as the wheels of [`world:addWheeledVehicle`](#worldaddwheeledvehicleoptions) take. A point is a `Vec2` or a table of its two numbers, and `component:get` returns a list of `Vec2` values. |
| `trackLongitudinalFriction`, `trackLateralFriction` | number | `4`, `1` | The friction of a wheel of a track along and across it, as the wheels of [`world:addTrackedVehicle`](#worldaddtrackedvehicleoptions) take. |
| `driven` | boolean | `false` | Whether the engine turns the wheel. A vehicle on tracks needs one driven wheel on each track. |
| `track` | string | `'none'` | The track of the wheel of a vehicle on tracks, `'left'` or `'right'`. |

Another key raises `The "vehicleWheel3d" component has no property "<key>".`, a value of another kind raises a sentence that names the property and what it takes, such as `The property "lateralFriction" of the "vehicleWheel3d" component takes an array.`, and a number that is not finite raises a sentence such as `The property "radius" of the "vehicleWheel3d" component takes a finite number.`.

### Vehicle3D properties

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `forward`, `right` | number | read and write | The throttle and the steering, from -1 to 1, with the meanings of a [`WheeledVehicle3D`](#wheeledvehicle3d-properties). |
| `brake`, `handBrake` | number | read and write | The brake and the hand brake, from 0 to 1. |
| `leftRatio`, `rightRatio` | number | read and write | The shares of the tracks of a vehicle on tracks, with the meanings of a [`TrackedVehicle3D`](#trackedvehicle3d-properties), `1` by default. |
| `built` | boolean | read | Whether the vehicle is built in a world. |
| `rpm` | number | read | The revolutions per minute of the engine, `0` before it builds. |
| `gear` | integer | read and write | The gear, `0` before it builds. Writing it before it builds raises `The vehicle has not built yet, so it has no gearbox. Give the world of its tree a physics world with "physics3d.world" first.`. |
| `wheelCount` | integer | read | The number of wheels it built with, `0` before it builds. |
| `body` | Body3D | read | The chassis, or `nil` before it builds, which belongs to the vehicle as the chassis of a `WheeledVehicle3D` does. |
| `valid` | boolean | read | Whether the component still lives. |

The inputs belong to the component, so they stay over a rebuild, and a rebuild after a change of `drive` takes them too, so an input out of the range of either kind of vehicle raises the sentence of that kind. Reading `body` or a wheel of a vehicle whose world has no physics world raises `The vehicle has no physics world. Give the world of its tree one with "physics3d.world" first.`.

### Vehicle3D methods

| Method | Returns | Meaning |
| --- | --- | --- |
| `wheel(index)` | table | The state of the wheel at the place `index`, in the order of the children of the node, with the fields of [`vehicle:wheel`](#vehiclewheelindex). |

## Boat3D

A `Boat3D`, named `haylen.Boat3D` in messages, drives a dynamic body that floats on the water of a [`ForceField3D`](#forcefield3d) of the kind `'buoyancy'`: a propeller at a point of the hull pushes it and a rudder steers it by turning that push, while the water holds the hull more across its direction than along it. Its world runs it before every step, in C++. The [guide](../3d/physics.md#vehicles) explains how it moves. Its world keeps it until its `destroy`, until its hull ends or until the world ends. Every member but `valid` and `destroy` raises `The 3D boat was destroyed.` once it is gone, and `The 3D physics world of the boat was destroyed.` once its world is gone.

### world:addBoat(options)

Makes a boat of the world on a body that the app made. The table `options` needs `body` and `water`, and an unknown key raises `Unknown option "<key>".`. Points and directions are in the space of the body, which faces negative `z` and has `y` up unless `forward` and `up` say otherwise. The boat keeps its body and its water alive, while the body stays a body of the world that the app changes and destroys as any other.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `body` | Body3D | required | The hull, a dynamic body of the world light enough to float. |
| `water` | ForceField3D | required | The water it floats on, a force field of the kind `'buoyancy'` of the world. |
| `thrustPoint` | Vec3 | `{0, 0, 2}` | Where the propeller pushes, under the surface and behind the center of mass, so the rudder turns the boat. |
| `forward`, `up` | Vec3 | `{0, 0, -1}`, `{0, 1, 0}` | The forward and up directions of the hull, unit vectors at a right angle. |
| `maxThrust` | number | `5000` | The most the propeller pushes, in newtons. |
| `maxRudderAngle` | number | `0.5` | How far the rudder turns the push, in radians. |
| `forwardDrag`, `sideDrag`, `turnDrag` | number | `0.1`, `2`, `1` | The rates per second at which the hull loses its speed through the water along its direction, across it and in turns around its up direction. A drag of `1` takes away about 63 percent of that speed each second. |

- A missing body or water raises `A 3D boat needs the options "body", the dynamic body of its hull, and "water", a force field of the kind "buoyancy" that it floats on.`.
- A body that is not a live dynamic body of the world raises `A 3D boat needs the option "body", a live dynamic body of its world.`, and a field of another kind or world raises `A 3D boat floats on water, a force field of the kind "buoyancy" of its world.`.
- Directions that are not unit vectors at a right angle raise `The "forward" and "up" directions of a 3D boat must be vectors of length one at a right angle.`, and other values out of range raise `A 3D boat needs a finite "thrustPoint" and a "maxThrust", a "maxRudderAngle" and drags of zero or more.`.

```lua
local lake = world:addForceField({kind = 'buoyancy', position = {0, -5, 0}, size = {400, 10, 400}, linearDrag = 0.5, angularDrag = 0.05})
local hull = world:addBody({shape = physics3d.newBox({2, 1, 5}, {density = 300}), position = {0, 0.5, 0}})
local boat = world:addBoat({body = hull, water = lake, thrustPoint = {0, -0.4, 2.4}, maxThrust = 12000})
```

### boat:destroy()

Stops the boat at once and leaves its body to the world. Destroying a destroyed boat does nothing.

### Boat3D properties

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `forward` | number | read and write | The throttle, from -1, full astern, to 1. A throttle wakes the body. |
| `right` | number | read and write | The rudder, from -1, left, to 1, right. A value out of range raises `The "forward" and "right" inputs of a 3D boat go from -1 to 1.`. |
| `inWater` | boolean | read | Whether the hull touched the water in the last step. |
| `body` | Body3D | read | The hull. |
| `water` | ForceField3D | read | The water it floats on. |
| `valid` | boolean | read | Whether the boat and its world live. |

## SoftBodyShape3D

A `SoftBodyShape3D`, named `haylen.SoftBodyShape3D` in messages, is the template of soft bodies: the vertices of a cloth, a rope or a soft volume at rest, the faces that collide and catch the pressure and the wind, and the constraints that hold the vertices together. A template never changes, so many soft bodies of any world share one. The [guide](../3d/physics.md#soft-bodies) explains how soft bodies move. Vertices count from one, like a Lua array.

Every maker takes these keys beside its own, and an unknown key raises `Unknown option "<key>".`:

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `mass` | number | `1` | The mass of the template in kilograms, which spreads over the vertices that are not pinned. |
| `stretchCompliance` | number | `0` | How much the edges of the faces and of the list `edges` give under a force, in meters per newton, so `0` holds them rigid. |
| `shearCompliance` | number | `0` | How much the edge across each quad of two faces gives. |
| `bend` | string | `'distance'` | How the faces resist folding along the edges they share: `'none'`, `'distance'`, through an edge across each pair of faces, or `'dihedral'`, through the angle between them, which costs the most and holds faces that start bent. |
| `bendCompliance` | number | `0` | How much the bend of the faces and the bend edges give. |
| `volumeCompliance` | number | `0` | How much the tetrahedra give, which keep the volume of a solid. |
| `tether` | string | `'none'`, `'geodesic'` for a pinned cloth, `'straight'` for a pinned rope | A tether keeps each vertex within its rest distance of the nearest pinned vertex, or of each pinned vertex that lies as far, `'straight'` in a line or `'geodesic'` along the edges, so a long cloth or rope never stretches under its own weight. A tether without a pinned vertex raises `A tether of a 3D soft body holds its vertices to its pinned vertices, so it needs a pinned vertex.`. |
| `tetherStretch` | number | `1` | How much longer than at rest a tether lets a vertex go, 1 or more. |
| `backend` | string | The selected backend | The name of the [backend](#backends-and-categories) that makes the template, which only the worlds of that backend take. |

A negative compliance or a mass that is not above zero raises a sentence that names the value.

### physics3d.newCloth(options)

Makes a cloth of `columns` by `rows` vertices that spans `width` meters along `x` and `height` along `y`, centered on the origin and facing positive `z`. Its vertices go row by row from the top left corner, so the top row holds the first `columns` vertices, and its quads split along alternating diagonals.

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `width`, `height` | number | `1`, `1` | The size of the cloth in meters. |
| `columns`, `rows` | integer | `11`, `11` | The vertices along each side, from 2 to 1024. |
| `pin` | string | `'none'` | The vertices that hold the cloth: `'none'`, `'topEdge'`, `'topCorners'`, `'corners'` or `'leftEdge'`. |

```lua
local flag = physics3d.newCloth({width = 2, height = 1.2, columns = 21, rows = 13, pin = 'leftEdge', bendCompliance = 0.001})
```

### physics3d.newRope(options)

Makes a rope from `start` to `end` in `segments` links, whose vertices go from the start to the end. An edge across each two links holds its bend.

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `start`, `end` | Vec3 | `{0, 0, 0}`, `{0, -1, 0}` | The two ends of the rope in its own space. Lua names the key `end` as `['end']`. |
| `segments` | integer | `10` | The links of the rope, from 1 to 1024. |
| `pinStart`, `pinEnd` | boolean | `true`, `false` | Whether each end is pinned. |

```lua
local rope = physics3d.newRope({start = {0, 0, 0}, ['end'] = {0, -3, 0}, segments = 24})
```

### physics3d.newSoftBox(options)

Makes a soft box of `size` meters, `{1, 1, 1}` by default, filled with tetrahedra between `resolution` vertices along each side, from 2 to 1024, `4` by default.

```lua
local jelly = physics3d.newSoftBox({size = {0.6, 0.6, 0.6}, resolution = 5, volumeCompliance = 0.0001})
```

### physics3d.newSoftSphere(options)

Makes a closed sphere of `rings` rings of `segments` vertices between its two poles, which the `pressure` of its soft body fills like a balloon. Its `radius` is `0.5`, its `rings` `12`, from 1 to 1024, and its `segments` `24`, from 3 to 1024, unless the options say otherwise. Its `stretchCompliance` and `shearCompliance` are `0.0001` and its `bend` is `'none'`, so the pressure comes to rest against edges that give a little, as the [guide](../3d/physics.md#pressure) explains.

```lua
local ball = world:addSoftBody({shape = physics3d.newSoftSphere({radius = 0.5, rings = 8, segments = 16, mass = 20}), position = {0, 2, 0}, pressure = 267})
```

### physics3d.newSoftBodyShape(options)

Makes a template of a mesh of the app, such as the cloth of a model.

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `vertices` | list of Vec3 or FloatBuffer | required | The vertices at rest, or three numbers for each vertex. |
| `faces` | list | none | Three vertices for each face, whose corners run counter-clockwise on their front, outward on a closed surface. |
| `edges`, `bendEdges` | list | none | Two vertices for each edge beside those the faces give, which take `stretchCompliance`, or `bendCompliance` for a bend edge. |
| `tetrahedra` | list | none | Four vertices for each tetrahedron, which keeps the volume of a solid. |
| `pinned` | list | none | The pinned vertices, which no force moves and the app moves itself. |
| `inverseBinds` | list of numbers or FloatBuffer | none | Sixteen numbers for each joint of a skin, column by column, which take the skinned vertices from the space of the soft body into the space of the joint. |
| `skinned` | list | none | The skinned vertices, tables `{vertex, joints, weights, maxDistance, backStopDistance, backStopRadius}` that follow up to four joints by their weights and move away from their skinned place by at most `maxDistance` meters, `0` by default, which holds them there. A back stop keeps a vertex out of a sphere of `backStopRadius` meters, `40` by default, that starts `backStopDistance` meters behind its skinned place, against the normal of its faces, which approximates the body under the cloth. |

- Vertices that are not finite raise `The vertices of a 3D soft body must have finite coordinates.`.
- Faces, edges or tetrahedra whose count does not fit raise `The faces of a 3D soft body take three vertices each.`, `The edges of a 3D soft body take two vertices each.` and `The tetrahedra of a 3D soft body take four vertices each.`.
- A face, an edge or a tetrahedron that names a vertex past the last one, names one vertex twice or joins two vertices at the same place raises a sentence that says so, such as `The faces of a 3D soft body join different vertices, and one of them names a vertex twice.`, and a tetrahedron that lies flat raises `The tetrahedra of a 3D soft body hold a volume, and one of them lies flat.`.
- A skinned vertex without a weight above zero, or with a weight that names a joint without an inverse bind, raises a sentence that says what it takes.

```lua
local sail = physics3d.newSoftBodyShape({vertices = positions, faces = indices, pinned = {1, 2, 3}, bend = 'dihedral'})
```

### physics3d.newSoftBodyShapeAsync(options)

Makes the template of `physics3d.newSoftBodyShape` on the task pool, which suits a large cloth, and returns a promise that resolves with the template or rejects with the sentence of what is wrong.

The options also take two keys of the call, which `physics3d.newSoftBodyShape` does not take:

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `owner` | table or userdata | the [default owner](events.md#owners) | Gives the call up when the owner ends first. The promise then rejects with the code `cancelled`, which never stops the app. |
| `cancel` | `Cancellation` | none | Gives the call up when [`haylen.newCancellation`](haylen.md#haylennewcancellation) cancels it first, as the owner does. |

```lua
local shape = physics3d.newSoftBodyShapeAsync({vertices = positions, faces = indices, pinned = mast}):await()
```

### SoftBodyShape3D members

| Member | Type | Meaning |
| --- | --- | --- |
| `vertexCount` | integer | The vertices of the template. |
| `jointCount` | integer | The joints that its skinned vertices follow, as many as its inverse binds. |
| `backend` | string | The backend that made the template. |
| `shape:faces()` | list | The faces as three vertices each, counted from one, which a mesh that draws the soft body takes as its indices. |
| `shape:pinned()` | list | The pinned vertices of the template. |

## SoftBody3D

A `SoftBody3D`, named `haylen.SoftBody3D` in messages, is a cloth, a rope or a soft volume of a world, whose vertices the world moves in every step. Its vertices collide with the rigid bodies of the world and push them, while the queries of the world, sensors and virtual characters find rigid bodies alone. The [guide](../3d/physics.md#soft-bodies) explains how they move. Every member but `valid` and `destroy` raises `The 3D soft body was destroyed.` once it is gone, and `The 3D physics world of the soft body was destroyed.` once its world is gone. A vertex past the last one raises `The 3D soft body has <count> vertices, and the call names a vertex past the last one.`.

### world:addSoftBody(options)

Makes a soft body of a template. An unknown key raises `Unknown option "<key>".`, and a world that holds `maxBodies` bodies, rigid and soft together, raises a sentence that says to raise `maxBodies`.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `shape` | SoftBodyShape3D | required | The template. A missing one raises `A 3D soft body needs a template, the option "shape".`. |
| `position`, `rotation` | Vec3, Quat | the origin, no turn | Where the template goes in the world. |
| `iterations` | integer | `5` | The passes of the solver over the constraints in each collision step, from 1 to 255. More passes hold a cloth stiffer. |
| `pressure` | number | `0` | The pressure that fills a closed surface, in pascals times cubic meters. |
| `linearDamping` | number | `0.1` | The share of its speed that each vertex loses each second. |
| `maxLinearSpeed` | number | `500` | The fastest a vertex moves, in meters per second. |
| `gravityScale` | number | `1` | How much gravity pulls it. |
| `friction`, `restitution` | number | `0.6`, `0` | How its vertices slide on and bounce off what they touch. |
| `vertexRadius` | number | `0` | How far its vertices keep from what they collide with, in meters. |
| `sleepEnabled` | boolean | `true` | Whether it sleeps once its vertices rest. |
| `doubleSided` | boolean | `false` | Whether it collides with both sides of its faces. |
| `category`, `mask`, `group` | as for bodies | as for bodies | Its collision filter, as the options of the same names of `world:addBody` give it. |

```lua
local flag = world:addSoftBody({shape = physics3d.newCloth({pin = 'leftEdge'}), position = {0, 3, 0}})
```

### world:querySoftBodies(box, options)

Returns a new list of the soft bodies whose bounds overlap the [`Box3D`](math.md#box3d), such as for a wind that blows only on the cloth near the camera. The table `options` takes `mask`, the categories that the query takes, as the other queries take it, and every soft body without it.

```lua
local m = require('haylen.math')

for _, cloth in ipairs(world:querySoftBodies(m.box3d({-5, 0, -5}, {5, 4, 5}))) do
    print(cloth.vertexCount)
end
```

### softBody:readPositions(buffer, first)

Copies the position of every vertex in the world into the `FloatBuffer` `buffer`, three floats for each vertex in order, from the position `first`, 1 unless the call names another, which updates the mesh that draws the soft body in one call. The methods `softBody:readVelocities(buffer, first)` and `softBody:readNormals(buffer, first)` copy the velocities and the normals, where a normal is the average of the faces around the vertex by their areas. A buffer without three floats for each vertex raises `The vertices of the 3D soft body take <count> floats, three for each vertex, and the values hold <count>.`.

```lua
local positions = collections.newFloatBuffer(flag.vertexCount * 3)

function Scene:render()
    flag:readPositions(positions)
end
```

### softBody:writeVelocities(buffer, first)

Gives every vertex that is not pinned the velocity of the buffer, three floats for each vertex, and wakes the soft body.

### softBody:isPinned(vertex)

Tells whether the vertex is pinned. A pinned vertex keeps its place against every force until the app moves it.

### softBody:setPinned(vertex, pinned)

Pins the vertex where it stands, or lets it go, so it takes its share of the mass again and stops following its body.

### softBody:moveVertices(vertices, targets, seconds)

Moves each pinned vertex of the list `vertices` to its target, a `Vec3` of the list `targets` or three numbers of a `FloatBuffer` for each vertex, over the seconds, so it pulls the vertices around it as it goes, and keeps it at that velocity until it moves again, as a kinematic body does. A vertex that is not pinned raises `Only a pinned vertex of a 3D soft body moves to a target. Pin each vertex before it moves.`.

```lua
curtain:moveVertices({1, 2}, {{-1, 2, 0}, {-0.8, 2, 0}}, 0.5)
```

### softBody:attach(vertex, body)

Pins the vertex to the body where the vertex stands in the body now, so the vertex follows the body in every step, such as a flag on a moving pole or a rope tied to a crate. The body drags the soft body and feels none of its pull. The attachment ends with the body, and the vertex stays pinned where it was. A body of another world raises `A vertex of a 3D soft body attaches to a live body of its own world.`.

```lua
rope:attach(1, crane.hook)
```

### softBody:detach(vertex)

Ends the attachment of the vertex, which stays pinned where it is.

### softBody:skin(matrices, hard)

Moves the skinned vertices of the template to where the joints carry them, from the matrices of the joints in the world, a `FloatBuffer` of sixteen numbers for each joint, column by column, or a list of `Mat4` values, one for each inverse bind. Cloth then follows the character it is skinned to and simulates within the distance each vertex allows. With `hard` set to `true`, every skinned vertex goes to its skinned place, as the first skin of a soft body always does, which suits a teleport. A count of matrices other than the joints of the template raises `The template of the 3D soft body skins its vertices to <count> joints, and the skin received <count> matrices.`, and a matrix with a number that is not finite raises `The matrices of the joints of a 3D soft body must hold finite numbers.`.

```lua
function Scene:fixedUpdate(seconds)
    self.cape:skin(self.jointMatrices)
    self.world:step(seconds)
end
```

### softBody:applyWind(air, drag, seconds, options)

Drags each face of the awake soft body toward the velocity `air` for the next step of `seconds`, by the part of its area that faces the air: by the share `drag` of the difference each second, or, with `{acceleration = false}`, as a force of `drag` newtons for each square meter and each meter per second of the difference. A wind field calls it before every step for the soft bodies inside it.

### softBody:destroy()

Takes the soft body out of its world. Destroying a destroyed soft body does nothing.

### SoftBody3D properties

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `shape` | SoftBodyShape3D | read | The template. |
| `vertexCount` | integer | read | The vertices. |
| `bounds` | Box3D | read | The box that holds every vertex in the world. |
| `awake` | boolean | read and write | Whether it moves in the next step. |
| `iterations` | integer | read and write | The passes of the solver. |
| `pressure`, `linearDamping`, `maxLinearSpeed`, `gravityScale`, `friction`, `restitution`, `vertexRadius` | number | read and write | The options of the same names. A value below zero, or a gravity scale that is not finite, raises a sentence that names it. |
| `volume` | number | read | The volume that a closed surface holds, in cubic meters. |
| `category`, `mask`, `group` | integer | read and write | Its collision filter. |
| `valid` | boolean | read | Whether the soft body and its world live. |

## Ragdoll3D

A `Ragdoll3D`, named `haylen.Ragdoll3D` in messages, is a ragdoll of the bones of a [`Skeleton3D`](animation3d.md#skeleton3d): a dynamic body for each bone that has a part, joined to the body of its nearest ancestor with a part by a swing twist joint at the bone. It falls limp, follows a pose of the skeleton with the motors of its joints, or moves as kinematic bodies along an animation, and it reads its pose back for an animation to blend from. The [guide](../3d/physics.md#ragdolls-and-physical-animation) explains how. Parts count from one, in the order of the option `parts`. Its world keeps it until its `destroy`, until the body of its first part ends or until the world ends. Two values of the same ragdoll compare equal with `==`. Every member but `valid` and `destroy` raises `The 3D ragdoll was destroyed.` once it is gone, and `The 3D physics world of the ragdoll was destroyed.` once its world is gone.

### world:addRagdoll(options)

Makes a ragdoll in the rest pose of the skeleton, with every part dynamic and its motors off. An unknown key raises `Unknown option "<key>".`.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `skeleton` | Skeleton3D | required | The skeleton whose bones the parts follow. |
| `parts` | list | required | The parts, tables of the keys below, one for each bone that has a body. |
| `position`, `rotation` | Vec3, Quat | the origin, no turn | Where the skeleton stands in the world. |
| `motorFrequency`, `motorDamping` | number | `8`, `1` | The spring through which the motors drive toward a pose, in hertz and as a damping ratio. |
| `maxMotorTorque` | number | `500` | The most each motor drives with at a strength of 1, in newton meters. |
| `linearDamping`, `angularDamping` | number | `0.05`, `0.2` | The damping of every part. |
| `category`, `mask`, `group` | as for bodies | as for bodies | The collision filter of every part. |

Each part takes these keys:

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `bone` | string | required | The bone of the part. |
| `shape` | CollisionShape3D | required | The solid shape of its body. |
| `position`, `rotation` | Vec3, Quat | the origin, no turn | Where the shape sits in the space of the bone. |
| `mass` | number | the mass of the shape | The mass of the part in kilograms. |
| `axis` | Vec3 | `{0, 1, 0}` | The twist axis in the space of the bone, along the limb. |
| `swingLimit` | number | `0.5` | The half angle of the cone that the limb swings in, in radians. |
| `twistLower`, `twistUpper` | number | `-0.3`, `0.3` | How far the limb twists around its axis each way, in radians. |

- A bone that the skeleton lacks raises `A part of a 3D ragdoll names the bone "<bone>", which its skeleton lacks.`, and two parts on one bone raise `Two parts of a 3D ragdoll name the bone "<bone>". Give each bone one part at most.`.
- Parts that do not form one tree raise `The parts of a 3D ragdoll form one tree, so exactly one of them has no ancestor bone with a part.`.
- A missing shape or a value that a body or a joint refuses raises the sentence of [`world:addBody`](#worldaddbodyoptions) or of [`world:addJoint`](#worldaddjointtype-first-second-options).

```lua
local ragdoll = world:addRagdoll({
    skeleton = skeleton,
    position = {0, 0, 0},
    parts = {
        {bone = 'Hips', shape = physics3d.newBox({0.3, 0.2, 0.2}), position = {0, 0.1, 0}},
        {bone = 'Spine', shape = physics3d.newBox({0.32, 0.3, 0.2}), position = {0, 0.15, 0}, swingLimit = 0.6},
        {bone = 'Head', shape = physics3d.newSphere(0.12), position = {0, 0.1, 0}, swingLimit = 0.7},
        {bone = 'UpperArm.L', shape = physics3d.newCapsule(0.3, 0.06), position = {0, 0.15, 0}, swingLimit = 1.4, twistLower = -1, twistUpper = 1},
    },
})
```

### ragdoll:body(part) and ragdoll:joint(part)

Return the [`Body3D`](#body3d) of a part, and the [`Joint3D`](#joint3d) that holds it to its parent part, or `nil` for the root part. A part outside the ragdoll raises a bad argument error with `the part is outside the ragdoll`.

### ragdoll:findPart(bone)

Returns the part of the bone named `bone`, or `nil` for a bone without a part.

### ragdoll:setPose(pose, placement)

Places every part where the [`Pose3D`](animation3d.md#pose3d) `pose` and the placement `{position, rotation}` put its bone, at rest, such as when the ragdoll starts from the frame of an animation. A pose of another skeleton raises `A 3D ragdoll takes the poses of its own skeleton.`.

### ragdoll:moveToPose(pose, seconds, placement)

Moves every part of a kinematic ragdoll as a kinematic body to where the pose and the placement put its bone by the end of `seconds`, so an animated character pushes what it touches. A ragdoll that turns dynamic afterward keeps the velocities of these moves. A dynamic ragdoll raises `Only a kinematic 3D ragdoll moves along a pose. Make it kinematic first, or drive a dynamic one with its motors.`.

### ragdoll:driveToPose(pose)

Gives the motor of every joint the rotation of the pose as its target, which the motors drive toward by `motorStrength`.

```lua
function Scene:fixedUpdate(seconds)
    self.animator:update(seconds)
    self.ragdoll:driveToPose(self.pose)
    self.world:step(seconds)
end
```

### ragdoll:readPose(pose)

Writes the local transforms of the bones with parts into the pose from where the bodies are, and returns the position and the rotation of the placement that keeps the local transform of the root bone of the pose, so an animation blends from the fallen ragdoll to a clip that gets up. The bones without parts keep their local transforms.

```lua
local position, rotation = ragdoll:readPose(fallen)
```

### ragdoll:destroy()

Takes the bodies and joints of the ragdoll out of the world at once. Destroying a destroyed ragdoll does nothing.

### Ragdoll3D properties

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `partCount` | integer | read | The parts. |
| `kinematic` | boolean | read and write | Whether the parts move as kinematic bodies along `ragdoll:moveToPose`, or fall and follow their motors as dynamic bodies. |
| `motorStrength` | number | read and write | How hard the motors follow the target pose, from 0, which leaves the ragdoll limp, to 1, which drives at `maxMotorTorque`. A value outside 0 to 1 raises `The motor strength of a 3D ragdoll goes from 0, limp, to 1, which drives at its max motor torque.`. |
| `modifier` | SkeletonModifier3D | read | The [skeleton modifier](animation3d.md#skeletonmodifier3d) that joins the ragdoll to one animator of its skeleton, which [`animator:addModifier`](animation3d.md#animatoraddmodifiername-description-options) takes in place of a description, as the [guide](../3d/physics.md#ragdolls-and-physical-animation) shows. A kinematic ragdoll follows the pose before the modifier, which it leaves as it is, and a dynamic ragdoll takes that pose as the target of its motors while the animator shows where its bodies stand, mixed with the animation by the weight of the modifier. The first update after the modifier joins, or after `modifier:reset()`, places the parts at the pose at rest, and once the ragdoll is destroyed the modifier leaves the pose as it is. An animator of another skeleton raises `The modifier of a 3D ragdoll joins only an animator of the skeleton of the ragdoll. Give the animator the skeleton of the ragdoll.`. |
| `valid` | boolean | read | Whether the ragdoll and its world live. |

## Chain3D

A `Chain3D`, named `haylen.Chain3D` in messages, is a chain of rigid links, such as a chain, a rope of segments or a cable: links of one shape in a line, each a dynamic body joined to the next by a point joint at the end they share. Light links that hold a heavy load or take a hard pull stretch, tremble and come apart, so a chain that hangs from something ties each link and its end body to its start with a tether, a distance joint that lets it come no farther than its length along the chain, which holds the chain at its length under a heavy load and a hard pull along it. The [guide](../3d/physics.md#joints-that-stretch-or-shake) explains why. Links count from one, from the start. Its world keeps it until its `destroy`, until its first link ends or until the world ends. Every member but `valid` and `destroy` raises `The 3D chain was destroyed.` once it is gone, and `The 3D physics world of the chain was destroyed.` once its world is gone.

### world:addChain(options)

Makes a chain of links from `start` to `end` and returns it. An unknown key raises `Unknown option "<key>".`.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `start`, `end` | Vec3 or `{x, y, z}` | `{0, 0, 0}`, `{0, -1, 0}` | The ends of the chain, which it splits into links of one length. |
| `links` | integer | `10` | The links, from 1 to 4096. |
| `shape` | CollisionShape3D | a capsule | The shape of every link, which stands along its own `y` from one joint to the next. |
| `radius` | number | `0.05` | The radius of the capsules of the links without a `shape`. |
| `mass` | number | the mass of the shape | The mass of each link in kilograms. |
| `linearDamping`, `angularDamping` | number | `0.05`, `0.2` | The damping of every link. |
| `startBody`, `endBody` | Body3D | none | A body that the start hangs from, or that hangs from the end, joined at that end. |
| `pinStart`, `pinEnd` | boolean | `false` | Pins an end without a body to the world where it lies. |
| `tethers` | boolean | `true` | Ties each link and the end body to the start of a chain that hangs from a body or is pinned, so it never hangs longer than its length. |
| `breakForce` | number | none | The force in newtons that breaks a joint of the chain. The tethers past a joint that breaks or goes leave after that step, so the pieces fall apart. |
| `category`, `mask`, `group` | as for bodies | as for bodies | The collision filter of every link. |

- A count of links out of range raises `A 3D chain needs from 1 to 4096 "links", and it has <count>.`.
- Ends in one place raise `A 3D chain needs a "start" and an "end" of finite numbers in two different places.`, and a capsule without a radius raises `A 3D chain without a "shape" needs a "radius" above zero for the capsules of its links.`.
- An end with a body that is also pinned raises `An end of a 3D chain hangs from a body or is pinned to the world, so give it "startBody" or "pinStart", and "endBody" or "pinEnd", but not both.`, and an end body of another world or a destroyed one raises `The "startBody" and "endBody" of a 3D chain must be live bodies of its world.`.
- A value that a body or a joint refuses raises the sentence of [`world:addBody`](#worldaddbodyoptions) or of [`world:addJoint`](#worldaddjointtype-first-second-options).

```lua
local weight = world:addBody({shape = physics3d.newSphere(0.25), position = {0, 1.65, 0}, mass = 20})
local chain = world:addChain({start = {0, 5.5, 0}, ['end'] = {0, 1.9, 0}, links = 12, mass = 0.2, pinStart = true, endBody = weight})
print(chain.stretch) -- about 0.0
```

### chain:link(index) and chain:joint(index)

Return the [`Body3D`](#body3d) of a link, and the [`Joint3D`](#joint3d) before it, which holds it to the link before it or the first link to the start, or `nil` at a start that hangs free. The index one past the last link gives the joint to the end, or `nil` at an end that hangs free. An index outside the chain raises a bad argument error with `the link is outside the chain` or `the joint is outside the chain`.

### chain:destroy()

Takes the links and joints of the chain out of the world at once. Destroying a destroyed chain does nothing.

### Chain3D properties

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `linkCount` | integer | read | The links. |
| `linkLength`, `length` | number | read | The length of a link and of the whole chain at rest, in meters. |
| `stretch` | number | read | How much longer than at rest the chain hangs: the sum of the gaps that its joints opened between the ends they join, in meters. A joint that broke or left counts for none. |
| `tethered` | boolean | read and write | Whether the tethers hold the chain at its length. A chain made without tethers, or one that hangs free, raises `This 3D chain was made without tethers, or hangs free, so it has none to turn on or off.` when it is set. |
| `valid` | boolean | read | Whether the chain and its world live. |

## Articulation3D

An `Articulation3D`, named `haylen.Articulation3D` in messages, is a tree of links in reduced coordinates, such as a heavy chain, a ragdoll that never comes apart or a robot arm: its state is the place of its root and the angle, offset or rotation of each joint, so its joints never open however heavy the loads. Each link is a kinematic [`Body3D`](#body3d) of the world that the articulation moves at the end of every step. The [guide](../3d/physics.md#articulations) explains how it steps, what it collides with and what it costs. Links count from one, from the root. Its world keeps it until it is destroyed or the world ends. Every member but `valid` and `destroy` raises `The 3D articulation was destroyed.` once it is gone, and `The 3D physics world of the articulation was destroyed.` once its world is gone.

### world:addArticulation(options)

Makes an articulation of the links that `links` lists from the root down and returns it. An unknown key of the options or of a link raises `Unknown option "<key>".`.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `links` | list of tables | required | The links, from 1 to 64. The first one is the root. |
| `substeps` | integer | `4` | The parts each step splits into, from 1 to 16. More keep light links under a heavy pull steady. |
| `iterations` | integer | `8` | The passes over the contacts and limits in each substep, from 1 to 64. |
| `category`, `mask`, `group` | as for bodies | as for bodies | The collision filter of every link. The links of one articulation never collide with each other. |
| `parent` | Body3D | none | A body of the same world that carries the root. A dynamic body and the tree move each other, with the contacts of the body and the joints that hold it in the solve of the tree, a kinematic body carries the base with its own motion and a static body holds it where it stands. Without it, the root holds to the world. |
| `sleepEnabled` | boolean | `true` | Whether the tree falls asleep when it rests, as a body does. |

Each link is a table with these keys.

| Key | Type | Default | Meaning |
| --- | --- | --- | --- |
| `parent` | integer | none | The link that this one hangs from, listed before it. Only the root has none. |
| `joint` | string | `'spherical'` | The joint to the parent, or to the world for the root: `'free'`, which only the root takes, `'fixed'`, `'revolute'`, `'prismatic'` or `'spherical'`. |
| `shape` | CollisionShape3D | required | The shape of the link, a shape with a volume. |
| `position`, `rotation` | Vec3 and Quat | `{0, 0, 0}`, the identity | Where the link starts, in the world. |
| `mass` | number | the mass of the shape | The mass in kilograms. |
| `point` | Vec3 or `{x, y, z}` | `{0, 0, 0}` | The point of the world where the joint holds the link as it starts. |
| `axis` | Vec3 or `{x, y, z}` | `{0, 1, 0}` | In the world as the link starts, the axis that a revolute joint turns around, a prismatic joint slides along and the twist of a spherical joint turns around. |
| `lower`, `upper` | number | none | The limits of a revolute joint in radians, of a prismatic joint in meters and of the twist of a spherical joint in radians, within half a turn. |
| `swingLimit` | number | none | The cone around the `axis` that a spherical joint swings within, in radians, above zero and below half a turn. |
| `damping` | number | `0` | How much the joint resists its own velocity, in newton meters per radian per second or newtons per meter per second. |
| `stiffness` | number | `0` | How hard a spring pulls the joint to its target, in newton meters per radian or newtons per meter. |
| `friction` | number | `0.6` | The friction of the link against the bodies it touches. |

- An empty `links` raises `A 3D articulation needs the option "links", the links of its tree from the root down.`, and more than 64 raise `A 3D articulation holds at most 64 "links", and it has <count>.`.
- `substeps` or `iterations` out of range raise `The "substeps" of a 3D articulation go from 1 to 16, and its "iterations" from 1 to 64.`.
- A `parent` below 1 raises `The "parent" of a link of a 3D articulation is the number of a link listed before it, counting from one.`, a root with a parent raises `The first link of a 3D articulation is its root, which has no "parent".`, and another link without one, or with a parent listed after it, raises `Link <number> of a 3D articulation needs a "parent" listed before it, since only the first link is the root.`.
- A `parent` that is not a live body of the world raises `The "parent" of a 3D articulation must be a live body of its world, which carries the root of the tree. A root that holds to the world needs no parent.`, and a `free` root with a parent raises `The root of a 3D articulation that hangs from a "parent" needs a joint to it, such as "fixed", "revolute" or "spherical", instead of "free".`.
- A link that the joint, shape or values of its table do not fit raises a sentence that starts with `Link <number> of a 3D articulation`, such as `Link 3 of a 3D articulation has a "free" joint, which only the root takes.`, and says what the link needs.

```lua
local links = {{joint = 'revolute', shape = physics3d.newBox({0.2, 1, 0.2}), position = {0, 0.5, 0}, point = {0, 0, 0}, axis = {0, 0, 1}, lower = -1.5, upper = 1.5, damping = 2, stiffness = 200}}
links[2] = {parent = 1, joint = 'revolute', shape = physics3d.newBox({0.2, 1, 0.2}), position = {0, 1.5, 0}, point = {0, 1, 0}, axis = {0, 0, 1}, lower = -2, upper = 2, damping = 2, stiffness = 120}
local arm = world:addArticulation({links = links})
arm:setJointTarget(1, 0.8)
```

### articulation:link(index)

Returns the [`Body3D`](#body3d) of a link, which the app reads, queries and shows like any body. The articulation owns it, so moving, retyping, reshaping or destroying it raises `The link of a 3D articulation belongs to the articulation. Change it through the articulation.`. An index outside the articulation raises a bad argument error with `the link is outside the articulation`.

### articulation:jointType(index)

Returns the joint of a link, `'free'`, `'fixed'`, `'revolute'`, `'prismatic'` or `'spherical'`.

### articulation:jointPosition(index) and articulation:setJointPosition(index, value)

Read and set the angle of a revolute joint in radians or the offset of a prismatic joint in meters, from where it started. Setting it places the link and every link under it at once. Any other joint raises `Only a revolute or prismatic joint of a 3D articulation has a position and a velocity of its own. Read a spherical joint with its rotation.`.

### articulation:jointVelocity(index) and articulation:setJointVelocity(index, value)

Read and set the velocity of a revolute joint in radians per second or of a prismatic joint in meters per second.

### articulation:jointRotation(index) and articulation:setJointRotation(index, rotation)

Read and set the rotation of a spherical joint from where it started, the identity at the start. Setting it places the link and every link under it at once. Any other joint raises `Only a spherical joint of a 3D articulation has a rotation and an angular velocity of its own.`.

### articulation:jointAngularVelocity(index) and articulation:setJointAngularVelocity(index, velocity)

Read and set the angular velocity of a spherical joint in radians per second, in the axes of its link.

### articulation:setJointTarget(index, target)

Moves the target that the spring of a joint pulls it to: a number of radians or meters for a revolute or prismatic joint and a quaternion for a spherical joint, from where it started. The target is where the joint starts until this call moves it, and the spring pulls only with a `stiffness` above zero.

### articulation:applyForce(index, force, point, options)

Pushes a link with a force in newtons through the next step, at its center of mass or at a `point` of the world. It wakes the tree unless the options say `{wake = false}`, and then it acts only while the tree is awake.

### articulation:applyTorque(index, torque, options)

Turns a link with a torque in newton meters through the next step, and wakes the tree as `applyForce` does.

### articulation:setRootTransform(position, rotation)

Places a `free` root at a position and a rotation of the world, with every link of the tree, and wakes it. A root of another joint raises `Only the free root of a 3D articulation moves where the app places it. A root of another joint follows the world or its parent.`, as the properties of the root do.

### articulation:destroy()

Takes the articulation and its links out of the world at once. Destroying a destroyed articulation does nothing.

### Articulation3D properties

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `linkCount` | integer | read | The links. |
| `valid` | boolean | read | Whether the articulation and its world live. |
| `awake` | boolean | read and write | Whether the tree is awake. Setting it to `false` stops its links at once. |
| `rootPosition`, `rootRotation` | Vec3 and Quat | read and write | Where the root stands. Only a `free` root takes them. |
| `rootLinearVelocity` | Vec3 | read and write | The velocity of the center of mass of the root in meters per second. Only a `free` root takes it. |
| `rootAngularVelocity` | Vec3 | read and write | The angular velocity of the root in radians per second. Only a `free` root takes it. |

## GltfPhysics3D

A `GltfPhysics3D`, named `haylen.GltfPhysics3D` in messages, holds the bodies, triggers and joints that a [glTF document](gltf.md) describes with the extensions `KHR_physics_rigid_bodies` and `KHR_implicit_shapes`, added to a world. The [guide](../3d/physics.md#physics-of-gltf-files) explains what each part of the file becomes. Its world keeps it until it is destroyed or the world ends. Every member but `valid` and `destroy` raises `The glTF physics was destroyed.` once it is gone, and `The 3D physics world of the glTF physics was destroyed.` once its world is gone.

### world:addGltf(document, options)

Adds the physics of a scene of the document to the world, where the nodes of the scene stand, and returns a `GltfPhysics3D`. The collision systems that the filters of the file name are the categories of `physics3d.categories` in `haylen.json`. An unknown key of `options` raises `Unknown option "<key>".`.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `scene` | table | the default scene, or the first | A scene table of `document.scenes`. A document without scenes takes every node without a parent. |
| `position`, `rotation` | Vec3, Quat | the origin, no turn | Where the scene stands in the world. |

- A file whose physics a world cannot hold raises a sentence that names the file, the node and what to change, such as `The node 7 of the glTF file "models/level.gltf" moves as a body without a collider in it or in the children that move with it, which a body needs. Give it a collider.`, and adds nothing. The [guide](../3d/physics.md#physics-of-gltf-files) lists what the world refuses.
- A value of the wrong type raises a sentence that names the key, such as `The key "mass" of the motion of node 1 of the glTF file "models/level.gltf" must be a number above zero.`.
- A filter that names a system that is not a category raises `The collision filter <index> of the glTF file "<file>" names the collision system "<name>", which no category of "physics3d.categories" in "haylen.json" has. Add it there.`.

```lua
local level = gltf.read('models/level.gltf')
local physics = world:addGltf(level)
for _, entry in ipairs(physics.bodies) do
    print(entry.node.name, entry.body.type)
end
```

### physics:body(node)

Returns the [`Body3D`](#body3d) made for a node table of the document, a node with a motion, a collider outside every moving node or a trigger, or `nil`.

### physics:joint(node)

Returns the [`Joint3D`](#joint3d) made for a node table of the document whose node has a joint, or `nil`.

### physics:destroy()

Takes every body and joint that the physics made out of the world. Destroying a destroyed physics does nothing.

### GltfPhysics3D properties

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `bodies` | list | read | Tables of `node`, the node table, and `body`, in the order of the nodes. |
| `joints` | list | read | Tables of `node` and `joint`, in the order of the nodes. |
| `valid` | boolean | read | Whether the physics and its world live. |

## Sight3D

A `Sight3D`, named `haylen.Sight3D` in messages, is an eye on a body that sees the bodies within a cone after every step: within `range` meters of the eye, within `angle` radians around the direction it looks and with a clear line from the eye to the middle of their bounds. It sees the bodies whose category shares a bit with its `mask`, and a body in view stays in view until it passes `loseRange`, so a target at the edge does not flicker. Each body in view is a stimulus of sight in its perception, with the category of the body as its team. It works until its `destroy`, or until its body or its world ends, whether or not the app holds it. Every member but `valid` and `destroy` raises `The 3D sense was destroyed.` once it is destroyed.

### body:addSight(options)

Gives the body a sight and returns it. The table `options` is optional, and an unknown key raises `Unknown option "<key>".`.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `perception` | Perception | a new one | The [perception](ai.md#perception) it publishes into. |
| `angle` | number | `2.0944` | The whole angle of the cone in radians, above 0 and at most two pi, 120 degrees by default. |
| `range` | number | `20` | How far it sees, in meters. |
| `loseRange` | number | the range | How far a body in view goes before the sight loses it, at least the range. |
| `eye` | Vec3 | `{0, 0, 0}` | Where the eye sits, in the space of the body. |
| `forward` | Vec3 | `{0, 0, -1}` | Where the eye looks, in the space of the body, the forward of the engine by default. |
| `mask` | string, integer or list | every category | The categories of the bodies it sees. |
| `occluders` | string, integer or list | every category | The categories of the bodies that block its lines. |
| `enabled` | boolean | `true` | Whether it looks. One whose body is not enabled sees nothing until the body is enabled again. |

- An angle out of range raises `The angle of a 3D sight must be a number of radians above 0 and at most two pi.`.
- A range of zero or less raises `The range of a 3D sight must be a finite number of meters above zero.`, and a lose range below it raises `The lose range of a 3D sight must be a finite number of meters at or above its range.`.
- A forward of zero raises `The forward direction of a 3D sight must be a vector of finite numbers that is not zero.`.

```lua
local nodes = require('haylen.nodes')
local physics3d = require('haylen.physics3d')

local nodesWorld = nodes.newWorld()
local world = physics3d.world(nodesWorld)
local guard = world:addBody({type = 'kinematic', shape = physics3d.newBox({1, 2, 1})})
local eyes = guard:addSight({angle = math.rad(100), range = 25, eye = {0, 0.8, 0}, mask = 'player', occluders = 'walls'})
eyes.perception:on('perceived', function(record)
    print('The guard sees ' .. tostring(record.target))
end)
```

### sight:debugLines(rimSegments)

Returns a float buffer with six numbers for each line of the cone as the eye stands now: the lines from the eye to its rim at the range, the rim in `rimSegments` lines, 24 by default, and a line from the eye to each body in view. Draw them with the lines of a 3D drawing to tune the sight.

```lua
local lines = eyes:debugLines(16)
print(#lines / 6 .. ' lines')
```

### sight:destroy()

Stops the sight at once. Destroying a destroyed sight does nothing.

### Sight3D properties

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `visible` | list | read | The bodies in view after the last step. |
| `perception` | Perception | read | The perception it publishes into. |
| `angle`, `range`, `loseRange`, `eye`, `forward` and `enabled` | | read and write | The options of the same names. |
| `mask` and `occluders` | integer | read and write | The categories of the options, read as integers and written in any of their forms. |
| `valid` | boolean | read | Whether the sight lives. |

## Hearing3D

A `Hearing3D`, named `haylen.Hearing3D` in messages, is an ear on a body that hears the noises of [`world:reportNoise`](#worldreportnoiseposition-options) after every step: the noises within `range` meters of the ear and within their own range, whose team shares a bit with its `mask`. A noise is as strong as its loudness, fading to nothing at its range. With `occlusion` above zero, a noise whose line to the ear crosses a body of `occluders`, other than the bodies of the noise and of the ear, loses that share of its strength, so an occlusion of 1 blocks it. It works until its `destroy`, or until its body or its world ends, whether or not the app holds it. Every member but `valid` and `destroy` raises `The 3D sense was destroyed.` once it is destroyed.

### body:addHearing(options)

Gives the body a hearing and returns it. The table `options` is optional, and an unknown key raises `Unknown option "<key>".`.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `perception` | Perception | a new one | The [perception](ai.md#perception) it publishes into. |
| `range` | number | `30` | How far it hears, in meters. |
| `ear` | Vec3 | `{0, 0, 0}` | Where the ear sits, in the space of the body. |
| `mask` | string, integer or list | every category | The teams of the noises it hears. |
| `occlusion` | number | `0` | The share of its strength that a noise loses behind a wall, from 0 to 1. |
| `occluders` | string, integer or list | every category | The categories of the bodies that muffle noises. |
| `enabled` | boolean | `true` | Whether it listens. One whose body is not enabled hears nothing until the body is enabled again. |

- A range of zero or less raises `The range of a 3D hearing must be a finite number of meters above zero.`.
- An occlusion out of 0 to 1 raises `The occlusion of a 3D hearing must be a number from 0 to 1.`.

```lua
local ears = guard:addHearing({perception = eyes.perception, range = 35, occlusion = 0.6, occluders = 'walls'})
```

### hearing:destroy()

Stops the hearing at once. Destroying a destroyed hearing does nothing.

### Hearing3D properties

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `perception` | Perception | read | The perception it publishes into. |
| `range`, `ear`, `occlusion` and `enabled` | | read and write | The options of the same names. |
| `mask` and `occluders` | integer | read and write | The categories of the options, read as integers and written in any of their forms. |
| `valid` | boolean | read | Whether the hearing lives. |

## Body3D

A `Body3D`, named `haylen.Body3D` in messages, is an object of a world that collides with its shape. The method [`world:addBody`](#worldaddbodyoptions) makes one. Every member but `valid` and `destroy` raises `The 3D physics body was destroyed.` once the body is gone, and `The 3D physics world of the body was destroyed.` once its world is gone. Two values of the same body compare equal with `==`. The methods [`body:addSight`](#bodyaddsightoptions) and [`body:addHearing`](#bodyaddhearingoptions) give the body senses. The [guide](../3d/physics.md#bodies) explains the types of bodies and how they move. The function [`types.describe`](types.md#typesdescribename) of `haylen.types` describes `Body3D`, `PhysicsWorld3D`, `Joint3D`, `SoftBody3D`, `CollisionShape3D`, `Character3D` and `WheeledVehicle3D` with the units and marks of their properties, as [the 3D physics guide](../3d/physics.md#bodies-in-the-type-registry) explains.

### world:addBody(options)

Makes a body and returns it. The table `options` needs `shape`, and every other option is optional. An unknown key raises `Unknown option "<key>".`, and a value out of its range raises a sentence that names it, such as `The linear damping of a 3D body must be a finite number of zero or more.`.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `shape` | CollisionShape3D | none | The shape the body collides with. |
| `type` | string | `'dynamic'` | `'static'` never moves, `'kinematic'` moves only by its velocity and `moveTo`, and `'dynamic'` moves by forces and contacts. |
| `position` | Vec3 or `{x, y, z}` | `{0, 0, 0}` | Where the origin of the shape lies. |
| `rotation` | Quat or `{x, y, z, w}` | no turn | The rotation, a quaternion of length one. |
| `linearVelocity` | Vec3 or `{x, y, z}` | `{0, 0, 0}` | The velocity in meters per second, which a static body does not take. |
| `angularVelocity` | Vec3 or `{x, y, z}` | `{0, 0, 0}` | The spin in radians per second around each axis of the world. |
| `motionQuality` | string | `'discrete'` | `'discrete'` moves in jumps of one step, and `'linearCast'` sweeps the shape along its path, so a fast body never passes a thin wall. |
| `locks` | table | none | The axes the body keeps, `{x, y, z, rotationX, rotationY, rotationZ}` of booleans, such as `{z = true, rotationX = true, rotationY = true}` for a body that moves in the plane `x`, `y`. A body keeps at least one axis free. |
| `mass` | number | from the shape | The mass in kilograms, which scales the inertia of the shape with it. |
| `inertia` | Vec3 or `{x, y, z}` | from the shape | The inertia around the center of mass along the axes of the body, in kilograms times square meters. |
| `centerOfMass` | Vec3 or `{x, y, z}` | from the shape | The point the body turns around, in the space of the body. |
| `linearDamping` | number | `0.05` | How fast the body loses its speed, as the air slows it. |
| `angularDamping` | number | `0.05` | How fast the body loses its spin. |
| `gravityScale` | number | `1` | The share of the gravity of the world that pulls the body, `0` for none and negative to fall up. |
| `maxLinearSpeed` | number | `500` | The highest speed in meters per second. |
| `maxAngularSpeed` | number | `47.12` | The highest spin in radians per second, a quarter turn in each step of 60 hertz. |
| `friction` | number | `0.6` | How much the body grips what it slides on, 0 for ice and 1 for rubber on concrete. |
| `restitution` | number | `0` | How much the body bounces, 0 for none and 1 for a bounce that keeps its whole speed. |
| `frictionCombine` | string | `'average'` | How the friction of two touching bodies combines: `'average'`, `'minimum'`, `'multiply'` or `'maximum'`. Of the rules of the two bodies, the one later in that list wins. |
| `restitutionCombine` | string | `'average'` | How the restitution of two touching bodies combines, by the same rules. |
| `sleepEnabled` | boolean | `true` | Whether the body falls asleep once it rests. |
| `sensor` | boolean | `false` | Whether the body detects what enters it without pushing it, such as a trigger zone. |
| `collideWithStatic` | boolean | `false` | Whether a kinematic body or a sensor also meets static and kinematic bodies, such as a trigger that finds the walls. |
| `enhancedInternalEdgeRemoval` | boolean | the world option | Whether the body slides smoothly over the edges inside a mesh, which costs a little time. |
| `enabled` | boolean | `true` | Whether the body takes part in the simulation. A disabled body leaves the simulation and stops colliding until it is enabled again. It keeps its velocity for that moment. |
| `category` | string, integer or list | `1` | The categories of the body: the name of a category of `physics3d.categories`, an integer of 32 bits or a list of both. |
| `mask` | string, integer or list | every category | The categories the body collides with, in the forms of `category`. |
| `group` | integer | `0` | Bodies of the same positive group always collide and bodies of the same negative group never do, whatever their categories and masks. |
| `contactEvents` | boolean | `true` | Whether the contacts of the body report `contactBegin` and `contactEnd`. |
| `persistEvents` | boolean | `false` | Whether the contacts of the body report `contactPersist` in every step that they continue. |
| `hitEvents` | boolean | `false` | Whether the contacts of the body report `hit`. |
| `sensorEvents` | boolean | `true` | For a sensor, whether it reports visitors, and for any other body, whether sensors report it. |
| `sleepEvents` | boolean | `false` | Whether the body reports `bodyWake` and `bodySleep`. |

```lua
local physics3d = require('haylen.physics3d')
local scene = require('haylen.scene')

scene.push({
    load = function(self)
        local world = physics3d.world(scene.world(self))
        world:addBody({type = 'static', shape = physics3d.newBox({100, 1, 100}), position = {0, -0.5, 0}})
        local crate = world:addBody({shape = physics3d.newBox({1, 1, 1}, {density = 600}), position = {0, 4, 0}, friction = 0.6})
    end,
})
```

### body:applyForce(force, point, options)

Pushes the body with a force in newtons over the next step, at the world point `point` when the call names one, which also turns the body, and at its center of mass otherwise. Only a dynamic body takes forces, and any other raises `Only a dynamic 3D body takes forces.`.

The force wakes the body and starts its sleep timer again, unless the table `options` gives `wake = false`. A force that does not wake acts only while the body is awake and leaves its sleep timer running, so a body that a steady push holds at rest still falls asleep, as the bodies in a [force field](#forcefield3d) do. Pass `nil` for `point` to push at the center of mass with options. An unknown option raises `Unknown option "<key>".`.

```lua
function Scene:fixedUpdate(seconds)
    self.boat:applyForce({0, 0, -800}, self.boat.worldCenter)
    self.magnet:applyForce({0, 20, 0}, nil, {wake = false})
    self.world:step(seconds)
end
```

### body:applyImpulse(impulse, point)

Changes the velocity of the body at once by an impulse in newton seconds, at the world point `point` when the call names one. An impulse of the mass times a speed adds that speed, such as a kick or a jump.

```lua
ball:applyImpulse({0, ball.mass * 5, 0})
```

### body:applyTorque(torque, options)

Turns the body with a torque in newton meters around each axis of the world over the next step. The table `options` takes `wake`, as [`body:applyForce`](#bodyapplyforceforce-point-options) does.

### body:applyAngularImpulse(impulse)

Changes the spin of the body at once by an angular impulse.

### body:applyBuoyancy(water, seconds, options)

Floats a dynamic body in water for the next step of `seconds`, under the gravity of the world, by the volume of it under the surface, and returns whether it floated the body, which it does when any of it lies under the surface. The table `options` takes `wake`, as [`body:applyForce`](#bodyapplyforceforce-point-options) does, so water that does not wake floats the body only while it is awake and lets a body that floats in still water fall asleep. The table `water` takes `surface`, a point of the surface, `normal`, which points up out of the water, `{0, 1, 0}` by default, `buoyancy`, the density of the water over that of the body, 1 by default, so 1 floats it level and more lifts it, `linearDrag` and `angularDrag`, 0.5 and 0.01 by default, and `flow`, the velocity of the water. A [force field](#forcefield3d) of water does this for every body in it. A normal of zero raises `The normal of the surface of water must be a vector of finite numbers that is not zero.`.

```lua
world:addStepHook('before', function(seconds)
    boat:applyBuoyancy({surface = {0, waterLevel, 0}, buoyancy = 2}, seconds)
end)
```

### body:setTransform(position, rotation)

Teleports the body to the position, and to the rotation when the call names one, which suits spawning and respawning. A teleport skips the sweep of a linear cast and pushes out what the body lands in, so a body that should push and carry others moves with `moveTo` instead.

```lua
player:setTransform({0, 1, 0})
```

### body:moveTo(position, rotation, seconds)

Gives a kinematic or dynamic body the velocities that bring it to the transform after `seconds`, normally the time of one fixed step, so a moving platform or a door pushes and carries what touches it. A static body raises an error, and a time that is not above zero raises `A 3D body moves to a transform over a time above zero seconds.`.

```lua
function Scene:fixedUpdate(seconds)
    self.time = self.time + seconds
    self.lift:moveTo({0, 2 + math.sin(self.time) * 2, 0}, m.quat(), seconds)
    self.world:step(seconds)
end
```

### body:velocityAt(point)

Returns the velocity of a world point that moves with the body, with its spin, such as the speed of the ground under the feet of a character.

### body:resetMass()

Takes the mass, inertia and center of mass from the shape and its density again, forgetting the ones that were set.

### body:replaceShape(shape, options)

Gives the body another shape, as `body.shape = shape` does, and tells what changed. Without the option `changed`, every sleeping body around the shape before and the new one wakes. With it, only the bodies in and right around that box wake, so a crater in a large terrain leaves the props at its other end asleep.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `changed` | Box3D | none | The box in the space of the body that holds every part of the shape that changed. A box that leaves out a part that changed leaves a body that sleeps there hanging in the air. |

```lua
local m = require('haylen.math')

heights[31 * 129 + 22] = heights[31 * 129 + 22] - 0.05
local dug = physics3d.newHeightField(heights, 129, {scale = {2, 40, 2}})
ground:replaceShape(dug, {changed = m.box3d(m.vec3(40, -40, 60), m.vec3(44, 40, 64))}) -- The sample lies at 42, 62.
```

### body:addChild(shape, position, rotation)

Adds a child to the own copy of a mutable compound that the body took, at the position and rotation in the space of the body, and returns its index. A body whose shape is no mutable compound raises an error.

```lua
local ship = world:addBody({shape = physics3d.newCompound({{shape = hull}}, {mutable = true})})
local wing = ship:addChild(physics3d.newBox({4, 0.2, 1}), {2.5, 0, 0})
```

### body:removeChild(index)

Removes a child of the own mutable compound of the body. A dynamic body keeps at least one child, since a body without a volume has no mass.

### body:setChildTransform(index, position, rotation)

Moves a child of the own mutable compound of the body.

### body:renderTransform()

Returns the position and the rotation to draw the body at. In a world made with `interpolate`, they lie between the last two steps of the body by the interpolation of the frame clock, so the body draws smoothly when frames and fixed steps do not line up. Otherwise they are where the body is.

```lua
function Scene:render()
    self.model.transform = m.compose(self.crate:renderTransform())
    graphics3d.render(self.renderWorld, self.camera)
end
```

### body:destroy()

Destroys the body with its joints, and lets its `data` go at once. Its senses end with it, and so do the helpers that depend on it, such as a cast that moves with it. Destroying a destroyed body does nothing.

### Body3D properties

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `valid` | boolean | read | Whether the body and its world live. |
| `world` | PhysicsWorld3D | read | The world of the body. |
| `type` | string | read and write | The option `type`. A dynamic body needs a shape with a volume. |
| `position` | Vec3 | read and write | Where the body is. Writing it teleports the body, and tweens animate it in C++. |
| `x`, `y`, `z` | number | read and write | One part of the position. |
| `rotation` | Quat | read and write | The rotation of the body. Writing it teleports the body, and tweens animate it in C++. |
| `linearVelocity` | Vec3 | read and write | The velocity, which tweens animate in C++. A static body raises an error on a write. |
| `angularVelocity` | Vec3 | read and write | The spin, which tweens animate in C++. |
| `motionQuality` | string | read and write | The option `motionQuality`. |
| `locks` | table | read and write | The option `locks`, as a table of six booleans. |
| `mass` | number | read and write | The mass in kilograms. |
| `inertia` | Vec3 | read and write | The inertia around the center of mass along the axes of the body. |
| `centerOfMass` | Vec3 | read and write | The center of mass in the space of the body. |
| `worldCenter` | Vec3 | read | Where the center of mass is in the world. |
| `inverseInertia` | Mat3 | read | The inverse of the inertia around the center of mass in the axes of the world, as the body is turned now, with nothing on the axes that its locks hold. A body that is not dynamic raises `Only a dynamic 3D body has an inverse inertia.` |
| `linearDamping`, `angularDamping`, `gravityScale` | number | read and write | The options of the same names. |
| `maxLinearSpeed`, `maxAngularSpeed` | number | read and write | The options of the same names. |
| `friction`, `restitution` | number | read and write | The options of the same names. |
| `frictionCombine`, `restitutionCombine` | string | read and write | The options of the same names. |
| `sleepEnabled` | boolean | read and write | The option `sleepEnabled`. |
| `awake` | boolean | read and write | Whether the body is awake. Writing `true` wakes it and `false` sends it to sleep. |
| `sensor`, `collideWithStatic`, `enhancedInternalEdgeRemoval`, `enabled` | boolean | read and write | The options of the same names. |
| `category`, `mask` | integer | read and write | The options of the same names, read as integers and written in any of their forms. |
| `group` | integer | read and write | The option `group`. |
| `contactEvents`, `persistEvents`, `hitEvents`, `sensorEvents`, `sleepEvents` | boolean | read and write | The options of the same names. |
| `shape` | CollisionShape3D | read and write | The shape, or the own copy of a mutable compound. A new shape gives the body its mass unless the mass was set and wakes what rests on the body, while [`body:replaceShape`](#bodyreplaceshapeshape-options) wakes only what rests where the shape changed. |
| `bounds` | Box3D | read | The box that holds the body in the world. |
| `childCount` | integer | read | The children of the own mutable compound of the body. |
| `data` | any | read and write | A value of the app that the body keeps, such as the entity it belongs to. |

```lua
local m = require('haylen.math')
local tween = require('haylen.tween')

tween.to(door, 0.8, {rotation = m.fromAxisAngle(m.up(), math.pi / 2)}, {ease = 'quadOut'})
```

### Body errors

| Message | Cause |
| --- | --- |
| `A 3D body needs the option "shape", such as "physics3d.newBox({1, 1, 1})".` | The options of `world:addBody` hold no shape. |
| `A dynamic 3D body needs a shape with a volume, and a mesh has none. Make the body static or kinematic, or give it a convex hull or a compound of convex shapes.` | A dynamic body with a mesh, a heightfield or a plane. |
| `A 3D body locked on every axis never moves. Make it static without locks, or leave one axis free.` | Locks on all six axes of a body. |
| `A static 3D body never moves, so it takes no velocity. Make it kinematic to move it.` | A velocity given to a static body. |
| `Only a dynamic 3D body takes forces.` and the other sentences that start with `Only a dynamic` | A push of a static or kinematic body. |
| `The 3D physics world holds "maxBodies" bodies already.` and the rest of its sentence | A world that holds `maxBodies`. |
| `The 3D physics body was destroyed.` | A member of a destroyed body. |
| `No 3D collision category is named "<name>".` and the rest of its sentence | A name that `physics3d.categories` of `haylen.json` lacks. |
| `The option "mask" of a 3D body takes the names of categories or whole numbers of 32 bits.` | A category or mask that is neither. |
| `The 3D physics world of the body was destroyed.` | A member of a body whose world was destroyed. |
| `The box of what changed in the shape of a 3D body must have finite corners, the smallest at or below the largest on every axis.` | The option `changed` of `body:replaceShape` is empty or not finite. |
| `The shape of a 3D body was made by the 3D physics backend "<name>", and the world takes only shapes of its own backend "<name>".` | A shape of another backend. |

## CollisionShape3D

A `CollisionShape3D`, named `haylen.CollisionShape3D` in messages, is the collision shape of 3D bodies. The functions `physics3d.new...` make one. A shape never changes once it is made, so many bodies share one, and two values of the same shape compare equal with `==`. Round shapes stand along `y` around their middle. The [guide](../3d/physics.md#shapes) explains which shape suits which object.

Every shape belongs to the [backend](#backends-and-categories) that made it, and only the worlds of that backend take it. The option `backend` names the backend of a shape, the selected one by default, and `physics3d.newScaled`, `physics3d.newOffsetCenterOfMass` and `physics3d.newCompound` take the backend of the shapes they hold, unless the option `backend` of a compound names it, such as for a mutable compound that starts empty.

A shape with a volume takes a mass from its density, in kilograms per cubic meter, which is `1000` unless the option `density` says otherwise, the density of water. A mesh, a heightfield and a plane have no volume, so only static and kinematic bodies take them.

The convex radius rounds the edges of a box, a cylinder or a hull inside its size, which makes its collisions faster and steadier. A box or a cylinder takes `0.05` meters, or half of its smallest size when that is less, unless the option `convexRadius` gives a radius from 0 to that half. A hull takes `0.05` meters at most unless the option gives another most, and its radius shrinks to fit the hull.

| Option | Type | Default | Shapes | Meaning |
| --- | --- | --- | --- | --- |
| `density` | number | `1000` | Sphere, box, capsules, cylinders, hull | The density that gives the shape its mass. |
| `convexRadius` | number | `0.05`, or half the smallest size of a thinner box or cylinder | Box, cylinders, hull | The radius that rounds the edges, the most one of a hull. |
| `backend` | string | The selected backend, or that of the children of a compound | Every shape but a scaled one and an offset center of mass | The name of the backend that makes the shape. A name that no backend has raises `No 3D physics backend is named "<name>". The registered backends are "<names>".`. |

An unknown option raises `Unknown option "<key>".`.

### physics3d.newSphere(radius, options)

Makes a ball of the radius.

```lua
local ball = physics3d.newSphere(0.11)
```

### physics3d.newBox(size, options)

Makes a box of the full width, height and depth of the `Vec3` or `{x, y, z}` table `size`.

```lua
local crate = physics3d.newBox({1, 1, 1}, {density = 600})
```

### physics3d.newCapsule(height, radius, options)

Makes a capsule standing along `y`, whose `height` runs from the bottom of its lower cap to the top of its upper cap and is more than twice its radius. A capsule suits characters, since it slides over steps and edges.

```lua
local hiker = physics3d.newCapsule(1.8, 0.3)
```

### physics3d.newTaperedCapsule(height, topRadius, bottomRadius, options)

Makes a capsule whose caps have radii of their own, from the bottom of the lower cap to the top of the upper cap. The caps must not hold each other, so the height is more than the sum of the radii plus their difference. It stands around the middle between the centers of its caps.

```lua
local limb = physics3d.newTaperedCapsule(0.6, 0.06, 0.09)
```

### physics3d.newCylinder(height, radius, options)

Makes a cylinder standing along `y`, such as a barrel, or a wheel once its body turns it on its side.

```lua
local barrel = physics3d.newCylinder(0.9, 0.3, {density = 300})
```

### physics3d.newTaperedCylinder(height, topRadius, bottomRadius, options)

Makes a cylinder whose top and bottom have radii of their own, such as a bucket, or a cone when one of the radii is `0`. A radius below zero, or two radii of zero, raises `The top and bottom radii of a tapered cylinder must be finite numbers of zero or more, one of them above zero, which makes a cone.`.

```lua
local bucket = physics3d.newTaperedCylinder(0.4, 0.15, 0.12)
```

### physics3d.newConvexHull(points, options)

Makes the smallest convex solid that holds the points, from a `FloatBuffer` of three numbers for each point or a list of `Vec3` values. A hull takes from 4 to 65536 points within 1000 meters of its origin along each axis, which spread along every axis by at least a millimeter and a thousandth of the length of the hull, since the physics places every point on a face of the hull within a millimeter. A hull is the shape of a rock, a bottle or a simplified model.

```lua
local rock = physics3d.newConvexHull({{0, 0, 0}, {1, 0, 0}, {0, 1, 0}, {0, 0, 1}, {0.6, 0.6, 0.6}})
```

With `physics3d.newConvexHull(document, node, options)`, the hull holds every position of the mesh of a node of a [glTF document](gltf.md), a node table of `document.nodes`. The positions are in the space of the node, moved by the morph weights of the node and sized by its scale in the world, which mirrors them where it is negative and which the hull keeps, so a body with the world position and the world rotation of the node matches it. A node without a mesh raises `The node <index> of the glTF file "<file>" has no mesh to make a collision shape of.`.

```lua
local document = gltf.read('models/rock.glb')
local rock = physics3d.newConvexHull(document, document.nodes[1])
```

### physics3d.newMesh(positions, indices, options)

Makes a triangle mesh from the positions and the optional indices that [`spatial3d.newMeshBvh`](spatial3d.md) takes, or from a `MeshBvh3D` itself with `physics3d.newMesh(meshBvh, options)`. The table `options`, which is optional, takes only `backend`, since a mesh has no mass, and follows the indices, or `nil` in their place, such as `physics3d.newMesh(positions, nil, {backend = 'jolt'})`. The positions are a `FloatBuffer` of three numbers for each vertex or a list of `Vec3` values, and the indices name three vertices for each triangle, counted from 1. Without indices, the positions list every triangle in turn. The corners of a triangle run counter-clockwise on its front. Triangles without area are left out. A mesh is the shape of a level or a building that never moves.

```lua
local ground = physics3d.newMesh({{-50, 0, -50}, {50, 0, -50}, {50, 0, 50}, {-50, 0, 50}}, {1, 3, 2, 1, 4, 3})
```

With `physics3d.newMesh(document, node, options)`, the mesh takes the triangles, strips and fans of the mesh of a node of a glTF document as `physics3d.newConvexHull(document, node, options)` takes its positions. A mesh that draws no triangles, only points or lines, raises `The mesh of the node <index> of the glTF file "<file>" draws no triangles, so it makes no triangle mesh. Make a convex hull of it instead.`.

```lua
local level = gltf.read('models/level.glb')
local walls = physics3d.newMesh(level, level.nodes[2])
```

### physics3d.newHeightField(heights, sampleCount, options)

Makes a terrain of `sampleCount` rows of `sampleCount` heights, from a `FloatBuffer` or a list of numbers. The rows run along `z`, so the height of column `x` and row `z`, both counted from 1, is at `(z - 1) * sampleCount + x`. A sample lies at `offset + scale * (x - 1, height, z - 1)`. The side takes from 3 to 4096 samples.

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `scale` | Vec3 or `{x, y, z}` | `{1, 1, 1}` | The meters between samples along `x` and `z`, and the factor of the heights. Each part is above zero. |
| `offset` | Vec3 or `{x, y, z}` | `{0, 0, 0}` | Where the first sample lies. |
| `holes` | list of integers | none | The samples without collision, counted from 1, such as the mouth of a cave. |
| `backend` | string | The selected backend | The name of the backend that makes the shape. |

```lua
local heights = collections.newFloatBuffer(129 * 129)
local terrain = physics3d.newHeightField(heights, 129, {scale = {2, 40, 2}, offset = {-128, 0, -128}})
```

### physics3d.newPlane(normal, distance, options)

Makes the half of the space under a plane, whose `normal` points out of it and which lies `distance` meters from the origin along its normal. The plane collides within a cube of twice `halfExtent` meters around the origin of its body, `1000` unless the option says otherwise. A plane stands alone and is never the child of a compound.

```lua
local floor = physics3d.newPlane({0, 1, 0}, 0, {halfExtent = 200})
```

### physics3d.newCompound(children, options)

Makes one shape of the shapes of `children`, a list of tables `{shape, position, rotation}` in the space of the compound, such as a chair made of boxes. A compound takes up to 65536 children and no plane. With the option `mutable` set to `true`, each body that takes the compound gets a copy of its own whose children the body adds, removes and moves while it lives, which suits an object that grows or loses parts. A static compound needs at least one child, and a mutable one may start empty.

```lua
local chair = physics3d.newCompound({
    {shape = physics3d.newBox({0.5, 0.05, 0.5}), position = {0, 0.45, 0}},
    {shape = physics3d.newBox({0.5, 0.5, 0.05}), position = {0, 0.7, -0.225}},
})
```

### physics3d.newScaled(shape, scale)

Makes a shape that scales another by a `Vec3` or one number for every axis, which reuses one shape at many sizes. Spheres and capsules take the same scale on every axis, and cylinders the same scale on `x` and `z`. A negative scale mirrors the shape, and a scale of zero on an axis raises an error.

```lua
local tower = physics3d.newScaled(crate, {1, 4, 1})
```

### physics3d.newOffsetCenterOfMass(shape, offset)

Makes a shape that moves the center of mass of another by `offset` without moving the shape, such as the low center of mass that keeps a car on its wheels.

```lua
local car = physics3d.newOffsetCenterOfMass(physics3d.newBox({1.8, 1.2, 4.2}), {0, -0.4, 0})
```

### Asynchronous shapes

The functions `physics3d.newConvexHullAsync`, `physics3d.newMeshAsync` and `physics3d.newHeightFieldAsync` take the arguments of the functions without `Async` and build the shape on the task pool, so a large mesh or terrain never holds up a frame. Each returns a promise that resolves with the shape, or rejects with the sentence of the problem, which `await` returns as its second value. Their options also take two keys of the call, which the functions without `Async` do not take. The function `physics3d.newMeshAsync` takes them in a table of options after its other arguments, such as `physics3d.newMeshAsync(positions, nil, {owner = level})`. The two keys are:

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `owner` | table or userdata | the [default owner](events.md#owners) | Gives the call up when the owner ends first. The promise then rejects with the code `cancelled`, which never stops the app. |
| `cancel` | `Cancellation` | none | Gives the call up when [`haylen.newCancellation`](haylen.md#haylennewcancellation) cancels it first, as the owner does. |

```lua
async.spawn(function()
    local level, problem = physics3d.newMeshAsync(positions, indices):await()
    if level == nil then
        print(problem)
    end
end)
```

### CollisionShape3D properties

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `kind` | string | read | `sphere`, `box`, `capsule`, `taperedCapsule`, `cylinder`, `taperedCylinder`, `convexHull`, `mesh`, `heightField`, `plane`, `staticCompound`, `mutableCompound`, `scaled` or `offsetCenterOfMass`. |
| `backend` | string | read | The name of the backend that made the shape. |
| `bounds` | Box3D | read | The box that holds the shape in its own space. |
| `centerOfMass` | Vec3 | read | The center of mass in the space of the shape. |
| `volume` | number | read | The volume in cubic meters, 0 for a mesh, a heightfield and a plane. |
| `mass` | number | read | The mass in kilograms that the density gives the shape, 0 for a mesh, a heightfield and a plane. |
| `solid` | boolean | read | Whether the shape has a volume, so a dynamic body takes it. |

```lua
local crate = physics3d.newBox({1, 1, 1}, {density = 600})
print(crate.kind, crate.mass, crate.bounds.max.y) -- box 600.0 0.5
```

### shape:triangles()

Returns the triangles of the surface of the shape in its own space as a new [`FloatBuffer`](collections.md#floatbuffer), nine numbers for each triangle, the `x`, `y` and `z` of its three corners, which run counter-clockwise seen from outside. A curved shape, such as a sphere or a capsule, gives a surface of a few hundred triangles, a compound gives the triangles of its children where they lie, and a plane gives a square of its size. It suits a drawing of the shape, such as a mesh of [`haylen.graphics3d`](graphics3d.md#graphics3dnewmeshoptions), which takes the buffer as its positions.

```lua
local graphics3d = require('haylen.graphics3d')
local physics3d = require('haylen.physics3d')

local crate = physics3d.newBox({1, 1, 1})
local mesh = graphics3d.newMesh({positions = crate:triangles(), generateNormals = 0.5})
```

### shape:geometry()

Returns a new table with the geometry of the shape as the physics holds it, in the space of the shape, with the fields that the function that makes its kind takes. A drawing built from it matches what collides, such as a rounded box whose edges round by the convex radius the box resolved to.

| Kind | Fields |
| --- | --- |
| `sphere` | `radius` |
| `box` | `size` as a `Vec3` of the full width, height and depth, and `convexRadius`, the radius the box resolved to |
| `capsule` | `height` from the bottom of its lower cap to the top of its upper cap, and `radius` |
| `taperedCapsule` | `height`, `topRadius` and `bottomRadius` |
| `cylinder` | `height`, `radius` and `convexRadius` |
| `taperedCylinder` | `height`, `topRadius`, `bottomRadius` and `convexRadius` |
| `convexHull` | `points`, a `FloatBuffer` of three numbers for each corner of the solid, without the points inside it, and `convexRadius`, the radius the hull resolved to |
| `mesh` | `positions`, a `FloatBuffer` of nine numbers for each triangle, which list every triangle in turn |
| `heightField` | `heights` as a `FloatBuffer`, `sampleCount`, `scale`, `offset` and `holes`, the samples without collision counted from one, as the heightfield was made |
| `plane` | `normal` of length one, `distance` and `halfExtent` |
| `staticCompound` and `mutableCompound` | `children`, a list of tables `{shape, position, rotation}` in the space of the compound |
| `scaled` | `shape` and `scale` |
| `offsetCenterOfMass` | `shape` and `offset` |

A heightfield gives back the grid it was made from, although the physics keeps its heights in steps of a few millimeters on a grid of its own. The children of a compound and the shape of a scaled or offset shape are the shapes it was made from, in the places they were given, also for a compound of one child, which the physics holds as that child alone.

```lua
local tile = physics3d.newBox({1, 0.04, 1})
local box = tile:geometry()
print(box.size.y, box.convexRadius) -- 0.04 0.02
```

### Shape errors

| Message | Cause |
| --- | --- |
| `The radius of a sphere must be a finite number above zero.` and the other sentences that name a size of a shape | A size that is zero, negative or not a number. |
| `The convex radius of a box must be from 0 to <largest>, half of its smallest size.` | A convex radius larger than the shape. |
| `The height of a capsule, from the bottom of one cap to the top of the other, must be more than twice its radius. Make a sphere for a shorter one.` | A capsule shorter than its caps. |
| `The points of a convex hull lie too close to one plane or one line to hold a volume that the physics builds. Spread them along every axis by at least a millimeter and a thousandth of the length of the hull.` | A flat hull, or a hull thinner than a millimeter or than a thousandth of its length. |
| `The points of a convex hull lie within 1000 meters of its origin along each axis. Place the points around the origin of the hull and move its body instead.` | A point of a hull farther than 1000 meters from its origin along an axis. |
| `Item <item> of the indices of a mesh names vertex <index>, but the vertex count of the mesh is <count>.` | A mesh whose indices pass its vertices. |
| `A triangle mesh needs at least one triangle with an area, and every triangle of this one has its corners on one line.` | A mesh of flat triangles alone. |
| `A heightfield of <side> samples on each side needs <count> heights, and it has <found>.` | Heights that do not fill the grid. |
| `A plane stands alone and is never the child of a static compound. Give the plane a body of its own.` | A plane among the children of a compound. |
| `The scale does not suit the shape it scales.` and the rest of its sentence | A scale that the kind of the shape does not take. |
| `A triangle mesh holds more triangles than the physics takes in one shape. Split it into several bodies.` | A mesh larger than the backend holds. |

## Joint3D

A `Joint3D`, named `haylen.Joint3D` in messages, holds two bodies of a world together, or one body to the world. The method [`world:addJoint`](#worldaddjointtype-first-second-options) makes one. Every member but `valid` and `destroy` raises `The 3D physics joint was destroyed.` once the joint or one of its bodies is gone. A member that the type of the joint lacks raises a sentence that names the types that have it, such as `Only the joints "hinge" have an angle, and this joint is "fixed".`. Two values of the same joint compare equal with `==`. The [guide](../3d/physics.md#joints) explains which joint suits which object.

### world:addJoint(type, first, second, options)

Makes a joint of the type between the bodies `first` and `second`, or between `first` and the world when `second` is `nil`, and returns it. Every point and axis is in world space as the bodies stand when the joint is made. The angles, positions, limits and motors measure the second body against the first, and the body against the world in a joint to the world.

| Type | Holds |
| --- | --- |
| `'fixed'` | The bodies glued as they stand. |
| `'point'` | The bodies pinned at `point`, free to turn around it, such as a chain link. |
| `'distance'` | The anchors `point` and `secondPoint` between `lower` and `upper` meters apart, such as a rope or a spring. |
| `'hinge'` | The bodies turning around `axis` through `point`, such as a door or a wheel. |
| `'slider'` | The bodies moving along `axis`, such as a drawer or a piston. |
| `'cone'` | The `axis` of the second body inside a cone of `halfConeAngle` around the `axis` of the first. |
| `'swingTwist'` | A shoulder or a hip of a ragdoll: a swing inside the cone of `halfConeAngle` and `planeHalfConeAngle` and a twist around `axis` between `lower` and `upper`. |
| `'sixDof'` | Six degrees of freedom: each axis of `axes` free, limited or fixed, with a motor of its own. |
| `'path'` | The second body moving along the spline `path`, which moves with the first body, such as a roller coaster. |
| `'gear'` | Two hinges that turn together by `ratio`. |
| `'rackAndPinion'` | A hinge, the pinion, and a slider, the rack, that move together by `ratio` radians for each meter. |
| `'pulley'` | Two ropes from `point` and `secondPoint` over `fixedPoint` and `secondFixedPoint`, whose lengths add up to a constant. |

| Option | Type | Default | Meaning |
| --- | --- | --- | --- |
| `point` | Vec3 or `{x, y, z}` | `{0, 0, 0}` | Where the joint holds the first body, and the second unless `secondPoint` says otherwise. |
| `secondPoint` | Vec3 or `{x, y, z}` | `point` | Where the joint holds the second body. |
| `axis` | Vec3 or `{x, y, z}` | `{0, 1, 0}` | The axis of a hinge, a slider, a cone, a swing twist joint and the gear on the first body, and the `x` of a six degrees of freedom joint. |
| `normal` | Vec3 or `{x, y, z}` | `{1, 0, 0}` | The direction at a right angle to `axis` where the angle of a hinge is 0, the plane of a swing twist joint and the `y` of a six degrees of freedom joint. |
| `secondAxis` | Vec3 or `{x, y, z}` | `{0, 1, 0}` | The axis of the gear on the second body, or the axis of the rack. |
| `lower`, `upper` | number | none | The limits of a hinge or a twist in radians, from -pi to pi, of a slider in meters, and of the lengths of a distance joint or a pulley in meters. Both or neither. Without them a hinge, a slider and a twist are free and a distance joint and a pulley keep their length when made. |
| `limitSpring` | table | rigid | A spring that softens the limits of a hinge, a slider or a distance joint, as [Springs](#springs) describes. |
| `friction` | number | `0` | The torque or force that holds a hinge, a slider, a swing twist joint or a path still. |
| `halfConeAngle`, `planeHalfConeAngle` | number | `0` | The half angles of the cone of a cone or a swing twist joint, from 0 to pi. |
| `motor` | table | off | The motor of a hinge, a slider, a path or the twist of a swing twist joint, as [Motors](#motors) describes. |
| `swingMotor` | table | off | The motor of the swing of a swing twist joint. |
| `targetRotation` | Quat or `{x, y, z, w}` | no turn | The rotation that the motors of position of a swing twist joint and of the turns of a six degrees of freedom joint drive toward, in the space of the joint, whose `x` runs along `axis` and whose `y` along `normal`. It turns the second body against the first, so no turn holds the bodies as the joint found them. |
| `targetAngularVelocity` | Vec3 or `{x, y, z}` | `{0, 0, 0}` | The spin that the motors of a swing twist joint drive at. |
| `axes` | table | every axis free | The axes of a six degrees of freedom joint by name, `x`, `y`, `z`, `rotationX`, `rotationY` and `rotationZ`, each a table `{mode, lower, upper, limitSpring, friction, motor}` whose `mode` is `'free'`, `'limited'` or `'fixed'`. |
| `path` | Spline3D | none | The spline of a path joint. |
| `pathRotation` | string | `'free'` | How the body on a path turns: `'free'`, `'aroundTangent'`, `'aroundNormal'`, `'aroundBinormal'`, `'withPath'` or `'fixed'`. |
| `pathFraction` | number | `0` | Where on the path the body starts, from 0 to 1. |
| `ratio` | number | `1` | The ratio of a gear, a rack and pinion or a pulley, which stays as the joint is made. |
| `joints` | list | none | The two hinges of a gear, or the hinge and the slider of a rack and pinion, so it never drifts from them. It is destroyed with the first of them that goes. |
| `fixedPoint`, `secondFixedPoint` | Vec3 or `{x, y, z}` | `{0, 0, 0}` | The fixed points that the ropes of a pulley run over. |
| `priority` | integer | `0` | Joints of a higher priority are solved later in each pass, so they hold better. |
| `velocitySteps`, `positionSteps` | integer | `0` | More solver passes for the island of the joint, 0 for the passes of the world. |
| `collideConnected` | boolean | `false` | Whether the two bodies of the joint collide with each other. |
| `enabled` | boolean | `true` | Whether the joint holds its bodies. |
| `breakForce`, `breakTorque` | number | none | The force in newtons or the torque in newton meters that breaks the joint, as [Breaking joints](#breaking-joints) describes. |

```lua
local door = world:addBody({shape = physics3d.newBox({1, 2, 0.1}), position = {0.5, 1, 0}})
local hinge = world:addJoint('hinge', door, nil, {point = {0, 1, 0}, axis = {0, 1, 0}, normal = {1, 0, 0}, lower = 0, upper = math.pi / 2})
```

### Springs

A spring is a table `{mode, frequency, stiffness, damping}`. In the mode `'frequency'`, the default, `frequency` is in hertz and `damping` is the ratio of its damping, where 1 stops it without a bounce. In the mode `'stiffness'`, `stiffness` is in newtons per meter and `damping` in newton seconds per meter, or in newton meters and newton meter seconds per radian for a turn. The mode `'acceleration'` takes both for each kilogram that the joint moves, or for each unit of inertia, so one spring moves a light and a heavy body alike. A frequency or a stiffness of 0 makes the spring of a limit rigid.

### Motors

A motor is a table `{state, targetVelocity, targetPosition, maxForce, maxTorque, spring}`. Its `state` is `'off'`, `'velocity'`, which drives at `targetVelocity` in meters or radians per second, or `'position'`, which drives toward `targetPosition` in meters, radians or the share of a path, from 0 to 1, through its `spring`, 2 hertz with a damping of 1 unless it says otherwise. The motor drives with at most `maxForce` newtons and `maxTorque` newton meters.

A motor of position pushes by the stiffness of its spring times the way left to `targetPosition`, plus the damping times the way its speed misses `targetVelocity`. The target velocity is 0 unless the motor names one, so the joint comes to rest at its place. A spring with a `damping` and a `stiffness` of 0 holds no place: it brakes the joint softly, or takes it to `targetVelocity`. A motor of position whose spring has neither, or a `frequency` of 0, drives nothing and raises an error.

A motor of velocity of any strength stops at the limits of its joint and leaves them at once when it turns around, and a motor of position comes to rest on the limit before a `targetPosition` that lies past it, and goes on once the limits change to reach it. A joint that rests there does not press against the limit, so a push moves it softly off its stop. A hinge with limits turns between them and never the other way around, and so does the twist of a swing twist joint or of a joint of six degrees of freedom. A hinge without limits takes the short way to its `targetPosition`, so an angle beyond half a turn stands for the pose it names.

A swing twist joint drives its twist and its swing toward the joint's `targetRotation` and at its `targetAngularVelocity`. A six degrees of freedom joint drives each axis that moves along at the targets of its own motor, and each turning axis at the `targetVelocity` of its motor and toward the joint's `targetRotation`, because three angles of their own cannot name one rotation. The motor of a turning axis therefore takes no `targetPosition`, and one that names it raises an error.

```lua
six:setAxis('rotationY', {motor = {state = 'velocity', targetVelocity = 2}})
six:setAxis('rotationX', {motor = {state = 'position'}})
six.targetRotation = m.fromAxisAngle({1, 0, 0}, 0.8)
```

A door that closes slowly behind whoever opens it brakes with a damping alone:

```lua
hinge.motor = {state = 'position', spring = {mode = 'stiffness', damping = 40}}
```

```lua
wheel.motor = {state = 'velocity', targetVelocity = 12, maxTorque = 400}
```

### Breaking joints

A joint with `breakForce` or `breakTorque` is destroyed by the first step that loads it past one of them, and the world reports the event `jointBreak` of [`world:on`](#worldonevent-listener-options) once for it, after the step, with the joint and a table `{first, second, force, torque}`, where `second` is `nil` for a joint to the world. The joint is no longer valid in the listener, and it still compares equal with the values of it that the app keeps.

```lua
world:on('jointBreak', function(joint, info)
    print('A joint broke with a force of', info.force)
end)
```

### joint:setLimits(lower, upper)

Changes both limits at once, so the lower one never passes the upper one between two writes.

### joint:axis(name)

Returns the settings of an axis of a six degrees of freedom joint, as a table of the option `axes`.

### joint:setAxis(name, settings)

Changes an axis of a six degrees of freedom joint.

```lua
six:setAxis('x', {mode = 'limited', lower = -0.5, upper = 0.5, motor = {state = 'position', targetPosition = 0.2}})
```

### joint:destroy()

Destroys the joint. Destroying a destroyed joint does nothing.

### Joint3D properties

| Property | Type | Access | Meaning |
| --- | --- | --- | --- |
| `valid` | boolean | read | Whether the joint, its bodies and its world live. |
| `type` | string | read | The type of the joint. |
| `first`, `second` | Body3D | read | The bodies of the joint, `second` `nil` for a joint to the world. |
| `enabled`, `priority` | boolean, integer | read and write | The options of the same names. |
| `force`, `torque` | number | read | The force and torque that held the joint in the last step. |
| `breakForce`, `breakTorque` | number or nil | read and write | The options of the same names. |
| `lower`, `upper` | number | read | The limits, which `joint:setLimits` changes. |
| `limitSpring`, `motor`, `swingMotor` | table | read and write | The options of the same names. |
| `friction`, `halfConeAngle`, `planeHalfConeAngle` | number | read and write | The options of the same names. |
| `targetRotation` | Quat | read and write | The option `targetRotation`. |
| `targetAngularVelocity` | Vec3 | read and write | The option `targetAngularVelocity`. |
| `ratio` | number | read | The option `ratio`. |
| `angle` | number | read | The angle of a hinge in radians. |
| `position` | number | read | The position of a slider along its axis in meters. |
| `length` | number | read | The length between the anchors of a distance joint in meters. |
| `fraction` | number | read | How far the body on a path is, from 0 to 1. |

### Joint errors

| Message | Cause |
| --- | --- |
| `The 3D physics joint was destroyed.` | A member of a destroyed joint. |
| `Only the joints "hinge" have an angle, and this joint is "fixed".` and the other sentences that start with `Only the joints` | A member that the type of the joint lacks. |
| `A 3D joint holds two different bodies, or one body and the world.` | One body twice. |
| `A joint of the type "pulley" needs a second body.` | A path, a gear, a rack and pinion or a pulley without a second body. |
| `The limits of a 3D joint must be finite numbers, the lower one not above the upper one.` | Limits out of order. |
| `The normal of a 3D joint must stand at a right angle to its axis.` | A normal that leans along the axis. |
| `A path joint needs the option "path", a spline of two points or more.` | A path joint without a spline. |
| `A joint of the type "gear" takes as its joints two live hinges of its own world.` | A gear or a rack and pinion with other joints. |
| `The axes of a 3D joint are "x", "y", "z", "rotationX", "rotationY" and "rotationZ".` | An unknown name in `axes`. |

## Errors

| Message | Cause |
| --- | --- |
| `The ignored pair <n> of the contact rules of a 3D physics world needs a category on each side.` | Raised by `world.contactRules`, as [contact rules](#contact-rules) explain. |
| `The ignored groups <n> of the contact rules of a 3D physics world need a group other than 0 on each side.` | Raised by `world.contactRules`, as [contact rules](#contact-rules) explain. |
| `The material <n> of the contact rules of a 3D physics world needs a category on each side.` | Raised by `world.contactRules`, as [contact rules](#contact-rules) explain. |
| `The material <n> of the contact rules of a 3D physics world gives neither a friction nor a restitution.` | Raised by `world.contactRules`, as [contact rules](#contact-rules) explain. |
| `The material <n> of the contact rules of a 3D physics world needs a finite friction and restitution of zero or more.` | Raised by `world.contactRules`, as [contact rules](#contact-rules) explain. |
| `The option "<key>" of a contact rule of a 3D physics world takes the names of categories or whole numbers of 32 bits.` | Raised by `world.contactRules`, as [contact rules](#contact-rules) explain. |
| `The 3D physics world was destroyed.` | Raised by [PhysicsWorld3D](#physicsworld3d), as its section explains. |
| `Unknown option "<key>".` | Raised by `physics3d.world`, as its section explains. |
| `No 3D physics backend is named "<name>". The registered backends are "<names>".` | Raised by `physics3d.world`, as its section explains. |
| `The world already has a 3D physics world. Destroy it with "destroy" before you give the world one with other options.` | Raised by `physics3d.world`, as its section explains. |
| `A step of a 3D physics world takes a time of zero seconds or more.` | Raised by `world:step`, as its section explains. |
| `The 3D physics world has no event "<name>". Its events are "contactBegin", "contactPersist", "contactEnd", "hit", "sensorBegin", "sensorEnd", "bodyWake", "bodySleep", "jointBreak" and "destroyed".` | Raised by `world:on`, as its section explains. |
| `This list of bodies belongs to another 3D physics world.` | Raised by `world:readTransforms`, as its section explains. |
| `Body transforms need live bodies of this world.` | Raised by `world:readTransforms`, as its section explains. |
| `Body transforms take seven floats for each body.` | Raised by `world:readTransforms`, as its section explains. |
| `Only a 3D physics world made with "interpolate" blends the transforms of its bodies.` | Raised by `world:readTransforms`, as its section explains. |
| `The state of the 3D physics world was saved from a world that holds other bodies, soft bodies or joints, or other characters, vehicles, boats, articulations, ragdolls, chains, grabbers or force fields. Restore it into a world that holds the same ones, made in the same order.` | Raised by `world:restore`, as its section explains. |
| `No 3D physics world saved into this state. Save it with "save" before restoring it.` | Raised by `world:restore`, as its section explains. |
| `The portable state of a 3D world is damaged or was not made by this version of Haylen.` | Raised by `world:decode`, as its section explains. |
| `The portable state holds other bodies or joints than this 3D world. Restore it into a world that holds the same bodies and joints, made in the same order, such as a world that loads the same level and adds the same objects.` | Raised by `world:decode`, as its section explains. |
| `The option "mask" of a 3D physics query takes the names of categories or whole numbers of 32 bits.` | Raised by [Query filters](#query-filters), as its section explains. |
| `The bodies that a 3D physics query ignores must be live bodies of its world.` | Raised by [Query filters](#query-filters), as its section explains. |
| `The direction of the ray of a 3D physics query must have a length of one. Make the ray with "ray3d" of "haylen.math", which scales its direction.` | Raised by `world:raycast`, as its section explains. |
| `The length of the ray of a 3D physics query must be a number of zero or more, or "math.huge" for a ray without end.` | Raised by `world:raycast`, as its section explains. |
| `A 3D physics query takes a shape with a volume, and a <kind> has none. Give the query a convex shape or a compound of convex shapes.` | Raised by `world:castShape`, as its section explains. |
| `The motion of a shape of a 3D physics query must be a vector of finite numbers no longer than two thousand kilometers.` | Raised by `world:castShape`, as its section explains. |
| `The rotation of a 3D physics query must be a quaternion of length one.` | Raised by `world:castShape`, as its section explains. |
| `The radius of the sphere of a 3D physics query must be a number from 0 to a thousand kilometers.` | Raised by `world:querySphere`, as its section explains. |
| `The box of a 3D physics query must have its smallest corner at or below its largest corner on every axis.` | Raised by `world:queryBox`, as its section explains. |
| `An explosion needs a positive and finite "radius" and a finite "impulse".` | Raised by `world:explode`, as its section explains. |
| `The range of a noise must be a finite number of meters above zero.` | Raised by `world:reportNoise`, as its section explains. |
| `The loudness of a noise must be a number from 0 to 1.` | Raised by `world:reportNoise`, as its section explains. |
| `The source of a noise must be a live body of the world of its senses.` | Raised by `world:reportNoise`, as its section explains. |
| `This 3D body belongs to another 3D physics world.` | Raised by [BodyList3D](#bodylist3d), as its section explains. |
| `The 3D physics body was destroyed.` | Raised by [BodyList3D](#bodylist3d), as its section explains. |
| `The list holds <count> values, so a value goes at a position from 1 to <count + 1>.` | Raised by [BodyList3D](#bodylist3d), as its section explains. |
| `A list holds no nil. Take a value out with "remove".` | Raised by [BodyList3D](#bodylist3d), as its section explains. |
| `The list holds <count> values, so it has no position <index> to remove.` | Raised by [BodyList3D](#bodylist3d), as its section explains. |
| `The list is empty, so it has nothing to remove.` | Raised by [BodyList3D](#bodylist3d), as its section explains. |
| `A 3D physics world casts the ray batch now, so it takes no change until the cast ends.` | Raised by [RayBatch3D](#raybatch3d), as its section explains. |
| `A 3D physics world casts the ray batch now, so its hits are ready once the cast ends.` | Raised by [RayBatch3D](#raybatch3d), as its section explains. |
| `A ray batch holds at most 1048576 rays.` | Raised by `physics3d.newRayBatch`, as its section explains. |
| `The rays of a ray batch take seven floats for each ray: the origin, the direction and the length.` | Raised by `batch:writeRays`, as its section explains. |
| `The hits of a ray batch take eight floats for each ray: whether it hit, the distance, the point and the normal.` | Raised by `batch:readHits`, as its section explains. |
| `The 3D physics world of the cast was destroyed.` | Raised by [Raycast3D](#raycast3d), as its section explains. |
| `The direction of a ray cast must be a vector of finite numbers that is not zero.` | Raised by `world:addRaycast`, as its section explains. |
| `The body that a ray cast moves with must be a live body of its world.` | Raised by `world:addRaycast`, as its section explains. |
| `The body that a ray cast moves with was destroyed. Destroy the ray cast with its body.` | A ray cast updates after its body went another way than `body:destroy()` and before the next step ends the cast. |
| `A shape cast needs the option "shape", such as "physics3d.newSphere(0.3)".` | Raised by `world:addShapeCast`, as its section explains. |
| `The 3D physics world of the force field was destroyed.` | Raised by [ForceField3D](#forcefield3d), as its section explains. |
| `A 3D force field needs a positive "radius" for a sphere or a positive "size" on every axis for a box.` | Raised by `world:addForceField`, as its section explains. |
| `A 3D force field of water needs a box, whose top face is its surface. Give it a "size" instead of a "radius".` | Raised by `world:addForceField`, as its section explains. |
| `A 3D force field needs a finite "strength" and "flow" and a finite "direction" that is not zero.` | Raised by `world:addForceField`, as its section explains. |
| `The flow map of a 3D force field holds finite velocities that fill rows of "flowMapColumns" each.` | Raised by `world:addForceField`, as its section explains. |
| `An exclusion of a 3D force field moves with a live body of its own world.` | Raised by `world:addForceField`, as its section explains. |
| `The 3D physics world of the grabber was destroyed.` | Raised by [Grabber3D](#grabber3d), as its section explains. |
| `A 3D grabber needs a positive and finite "strength", and a "spring" with a positive and finite "frequency" and "damping".` | Raised by `world:addGrabber`, as its section explains. |
| `A 3D grabber takes a live dynamic body of its world.` | Raised by `grabber:grab`, as its section explains. |
| `The 3D physics world of the fracture was destroyed.` | Raised by [Fracture3D](#fracture3d), as its section explains. |
| `A body breaks into cut pieces only with a solid convex shape, and a shape of the kind "<kind>" is not one. Give the body its pieces, such as those of "haylen app bake fracture".` | Raised by `fracture:add`, as its section explains. |
| `A 3D fracture breaks live dynamic bodies of its own world.` | Raised by `fracture:add`, as its section explains. |
| `A 3D fracture shatters only the live bodies that it holds.` | Raised by `fracture:shatter`, as its section explains. |
| `The glTF file "<file>" holds no pieces of the node <index>. Bake them with "haylen app bake fracture".` | Raised by `physics3d.piecesFromGltf`, as its section explains. |
| `The 3D character was destroyed.` | Raised by [Character3D](#character3d), as its section explains. |
| `A 3D character needs the option "shape", such as "physics3d.newCapsule(1.8, 0.3)".` | Raised by `world:addCharacter`, as its section explains. |
| `The "up" direction of a 3D character must be a vector of length one.` | Raised by `world:addCharacter`, as its section explains. |
| `The "maxSlopeAngle" of a 3D character must be an angle from 0 to a quarter turn, in radians.` | Raised by `world:addCharacter`, as its section explains. |
| `A 3D character needs a shape with a volume, and a <kind> has none. Give it a capsule or a compound of convex shapes.` | Raised by `world:addCharacter`, as its section explains. |
| `The option "innerShape" of a 3D character takes a shape, or false for a character without a body.` | Raised by `world:addCharacter`, as its section explains. |
| `The 3D physics world holds "maxBodies" bodies already.` | Raised by `world:addCharacter`, as its section explains. |
| `The body of a 3D character belongs to the character. Change it through the character.` | Raised by [Character3D properties](#character3d-properties), as its section explains. |
| `The 3D rigid character was destroyed.` | Raised by [RigidCharacter3D](#rigidcharacter3d), as its section explains. |
| `A 3D rigid character needs the option "shape", such as "physics3d.newCapsule(1.8, 0.3)".` | Raised by `world:addRigidCharacter`, as its section explains. |
| `The mass of a 3D rigid character must be a number from 1e-9 to 1e15 kilograms, and its friction and gravity scale finite numbers of zero or more.` | Raised by `world:addRigidCharacter`, as its section explains. |
| `The 3D vehicle was destroyed.` | Raised by [WheeledVehicle3D](#wheeledvehicle3d), as its section explains. |
| `A 3D vehicle needs at least one wheel.` | Raised by `world:addWheeledVehicle`, as its section explains. |
| `A 3D vehicle needs the option "wheels", a list of wheel tables such as {position = {0.8, -0.2, -1.4}}.` | Raised by `world:addWheeledVehicle`, as its section explains. |
| `The wheels of a 3D vehicle need finite positions, directions that are not zero, an "up" and a "forward" that do not lie along one line, a radius and a "suspensionFrequency" above zero, a "suspensionMaxLength" of at least the "suspensionMinLength" and sizes and a "suspensionDamping" of zero or more.` | Raised by `world:addWheeledVehicle`, as its section explains. |
| `The "maxBrakeTorque" and "maxHandBrakeTorque" of the wheels of a 3D vehicle must be finite numbers of zero or more, and their "maxSteerAngle" an angle from 0 to a quarter turn, in radians.` | Raised by `world:addWheeledVehicle`, as its section explains. |
| `The engine of a 3D vehicle needs a "maxTorque", an "inertia" and an "angularDamping" of zero or more and a "minRPM" above zero and below its "maxRPM".` | Raised by `world:addWheeledVehicle`, as its section explains. |
| `The gearbox of a 3D vehicle needs at least one gear with a ratio above zero, and reverse gears with ratios below zero.` | Raised by `world:addWheeledVehicle`, as its section explains. |
| `The gearbox of a 3D vehicle needs times of zero or more, a "clutchStrength" above zero and a "shiftDownRPM" above zero and below its "shiftUpRPM", which an automatic gearbox keeps below the "maxRPM" of the engine.` | Raised by `world:addWheeledVehicle`, as its section explains. |
| `The differentials and anti-roll bars of a 3D vehicle name two different wheels, or a differential one wheel, by their places in the list of wheels.` | Raised by `world:addWheeledVehicle`, as its section explains. |
| `A 3D vehicle needs at least one differential, each with a "ratio" above zero, a "leftRightSplit" from 0 to 1, a "limitedSlipRatio" above 1 and an "engineTorqueRatio" of zero or more, and the "engineTorqueRatio" values of its differentials, their shares of the engine, must add up to 1.` | Raised by `world:addWheeledVehicle`, as its section explains. |
| `The "differentialLimitedSlipRatio" of a 3D vehicle must be a number above 1.` | Raised by `world:addWheeledVehicle`, as its section explains. |
| `The anti-roll bars of a 3D vehicle need a "stiffness" of zero or more.` | Raised by `world:addWheeledVehicle`, as its section explains. |
| `The "steeringSpeed" and "highSpeed" of a 3D vehicle must be finite numbers above zero, and its "highSpeedLock" a share from 0 to 1.` | Raised by `world:addWheeledVehicle`, as its section explains. |
| `The "tractionControl" of a 3D vehicle must be a share from 0, off, to 1, whole.` | Raised by `world:addWheeledVehicle`, as its section explains. |
| `The "longitudinalFriction" and "lateralFriction" of a wheel of a 3D vehicle are curves of at least one point, each a slip and a friction of zero or more, whose slips grow from each point to the next.` | Raised by `world:addWheeledVehicle`, as its section explains. |
| `A 3D motorcycle needs two wheels, the front wheel first.` | Raised by `world:addWheeledVehicle`, as its section explains. |
| `The "lean" of a 3D motorcycle needs a "maxAngle" from 0 to a quarter turn, in radians, and a "springConstant" and a "springDamping" of zero or more.` | Raised by `world:addWheeledVehicle`, as its section explains. |
| `The "maxPitchRollAngle" of a 3D vehicle must be an angle from 0 to half a turn, in radians, where half a turn is no limit.` | Raised by `world:addWheeledVehicle` and `world:addTrackedVehicle`, as their sections explain. |
| `The "forward" and "right" inputs of a 3D vehicle go from -1 to 1, and its "brake" and "handBrake" from 0 to 1.` | Raised by [WheeledVehicle3D properties](#wheeledvehicle3d-properties), as its section explains. |
| `The gearbox of the 3D vehicle has no such gear.` | Raised by [WheeledVehicle3D properties](#wheeledvehicle3d-properties), as its section explains. |
| `The body of a 3D vehicle belongs to the vehicle. Change it through the vehicle.` | Raised by [WheeledVehicle3D properties](#wheeledvehicle3d-properties), as its section explains. |
| `A 3D tracked vehicle needs the options "leftTrack" and "rightTrack", tables of "wheels", the places of the wheels of the track in the list of wheels, and "drivenWheel", the place of the wheel that the engine turns, such as {wheels = {1, 2, 3}, drivenWheel = 3}.` | Raised by `world:addTrackedVehicle`, as its section explains. |
| `Each track of a 3D tracked vehicle needs its wheels, by their places in the list of wheels, with its "drivenWheel" among them.` | Raised by `world:addTrackedVehicle`, as its section explains. |
| `Every wheel of a 3D tracked vehicle belongs to exactly one of its tracks.` | Raised by `world:addTrackedVehicle`, as its section explains. |
| `The tracks of a 3D tracked vehicle need an "inertia" and a "differentialRatio" above zero and an "angularDamping" and a "maxBrakeTorque" of zero or more.` | Raised by `world:addTrackedVehicle`, as its section explains. |
| `The "longitudinalFriction" and "lateralFriction" of the wheels of a 3D tracked vehicle must be finite numbers of zero or more.` | Raised by `world:addTrackedVehicle`, as its section explains. |
| `The "forward" input of a 3D tracked vehicle goes from -1 to 1, its "leftRatio" and "rightRatio" from -1 to 1 without 0, and its "brake" from 0 to 1.` | Raised by [TrackedVehicle3D properties](#trackedvehicle3d-properties), as its section explains. |
| `A vehicle handle needs a component of the type "vehicle3d".` | Raised by `physics3d.vehicle`, as its section explains. |
| `The "vehicle3d" component has no property "<key>".` | Raised by [The vehicle component](#the-vehicle-component), as its section explains. |
| `The vehicle of the node "<path>" does not build.` | Raised by [The vehicle component](#the-vehicle-component), as its section explains. |
| `The "vehicleWheel3d" component has no property "<key>".` | Raised by [The vehicleWheel3d component](#the-vehiclewheel3d-component), as its section explains. |
| `The vehicle has not built yet, so it has no gearbox. Give the world of its tree a physics world with "physics3d.world" first.` | Raised by [Vehicle3D properties](#vehicle3d-properties), as its section explains. |
| `The vehicle has no physics world. Give the world of its tree one with "physics3d.world" first.` | Raised by [Vehicle3D properties](#vehicle3d-properties), as its section explains. |
| `The events of a body need a component of the type "body3d".` | Raised by `physics3d.bodyEvents`, as its section explains. |
| `A body of a node needs a component of the type "body3d".` | Raised by `physics3d.body`, as its section explains. |
| `The "body3d" component has no property "<key>".` | Raised by [Body component properties](#body-component-properties), as its section explains. |
| `The body of the node "<path>" does not build.` | Raised by [Body component properties](#body-component-properties), as its section explains. |
| `The 3D boat was destroyed.` | Raised by [Boat3D](#boat3d), as its section explains. |
| `A 3D boat needs the options "body", the dynamic body of its hull, and "water", a force field of the kind "buoyancy" that it floats on.` | Raised by `world:addBoat`, as its section explains. |
| `A 3D boat needs the option "body", a live dynamic body of its world.` | Raised by `world:addBoat`, as its section explains. |
| `A 3D boat floats on water, a force field of the kind "buoyancy" of its world.` | Raised by `world:addBoat`, as its section explains. |
| `The "forward" and "up" directions of a 3D boat must be vectors of length one at a right angle.` | Raised by `world:addBoat`, as its section explains. |
| `A 3D boat needs a finite "thrustPoint" and a "maxThrust", a "maxRudderAngle" and drags of zero or more.` | Raised by `world:addBoat`, as its section explains. |
| `The "forward" and "right" inputs of a 3D boat go from -1 to 1.` | Raised by [Boat3D properties](#boat3d-properties), as its section explains. |
| `A tether of a 3D soft body holds its vertices to its pinned vertices, so it needs a pinned vertex.` | Raised by [SoftBodyShape3D](#softbodyshape3d), as its section explains. |
| `The vertices of a 3D soft body must have finite coordinates.` | Raised by `physics3d.newSoftBodyShape`, as its section explains. |
| `The faces of a 3D soft body take three vertices each.` | Raised by `physics3d.newSoftBodyShape`, as its section explains. |
| `The edges of a 3D soft body take two vertices each.` | Raised by `physics3d.newSoftBodyShape`, as its section explains. |
| `The tetrahedra of a 3D soft body take four vertices each.` | Raised by `physics3d.newSoftBodyShape`, as its section explains. |
| `The tetrahedra of a 3D soft body hold a volume, and one of them lies flat.` | Raised by `physics3d.newSoftBodyShape`, as its section explains. |
| `The 3D soft body was destroyed.` | Raised by [SoftBody3D](#softbody3d), as its section explains. |
| `The 3D soft body has <count> vertices, and the call names a vertex past the last one.` | Raised by [SoftBody3D](#softbody3d), as its section explains. |
| `A 3D soft body needs a template, the option "shape".` | Raised by `world:addSoftBody`, as its section explains. |
| `The vertices of the 3D soft body take <count> floats, three for each vertex, and the values hold <count>.` | Raised by `softBody:readPositions`, as its section explains. |
| `Only a pinned vertex of a 3D soft body moves to a target. Pin each vertex before it moves.` | Raised by `softBody:moveVertices`, as its section explains. |
| `A vertex of a 3D soft body attaches to a live body of its own world.` | Raised by `softBody:attach`, as its section explains. |
| `The template of the 3D soft body skins its vertices to <count> joints, and the skin received <count> matrices.` | Raised by `softBody:skin`, as its section explains. |
| `The matrices of the joints of a 3D soft body must hold finite numbers.` | Raised by `softBody:skin`, as its section explains. |
| `The 3D ragdoll was destroyed.` | Raised by [Ragdoll3D](#ragdoll3d), as its section explains. |
| `A part of a 3D ragdoll names the bone "<bone>", which its skeleton lacks.` | Raised by `world:addRagdoll`, as its section explains. |
| `Two parts of a 3D ragdoll name the bone "<bone>". Give each bone one part at most.` | Raised by `world:addRagdoll`, as its section explains. |
| `The parts of a 3D ragdoll form one tree, so exactly one of them has no ancestor bone with a part.` | Raised by `world:addRagdoll`, as its section explains. |
| `A 3D ragdoll takes the poses of its own skeleton.` | Raised by `ragdoll:setPose`, as its section explains. |
| `Only a kinematic 3D ragdoll moves along a pose. Make it kinematic first, or drive a dynamic one with its motors.` | Raised by `ragdoll:moveToPose`, as its section explains. |
| `The motor strength of a 3D ragdoll goes from 0, limp, to 1, which drives at its max motor torque.` | Raised by [Ragdoll3D properties](#ragdoll3d-properties), as its section explains. |
| `The modifier of a 3D ragdoll joins only an animator of the skeleton of the ragdoll. Give the animator the skeleton of the ragdoll.` | Raised by `animator:addModifier` for the `modifier` of a ragdoll, as [Ragdoll3D properties](#ragdoll3d-properties) explains. |
| `The 3D chain was destroyed.` | Raised by [Chain3D](#chain3d), as its section explains. |
| `A 3D chain needs from 1 to 4096 "links", and it has <count>.` | Raised by `world:addChain`, as its section explains. |
| `A 3D chain needs a "start" and an "end" of finite numbers in two different places.` | Raised by `world:addChain`, as its section explains. |
| `A 3D chain without a "shape" needs a "radius" above zero for the capsules of its links.` | Raised by `world:addChain`, as its section explains. |
| `An end of a 3D chain hangs from a body or is pinned to the world, so give it "startBody" or "pinStart", and "endBody" or "pinEnd", but not both.` | Raised by `world:addChain`, as its section explains. |
| `The "startBody" and "endBody" of a 3D chain must be live bodies of its world.` | Raised by `world:addChain`, as its section explains. |
| `This 3D chain was made without tethers, or hangs free, so it has none to turn on or off.` | Raised by [Chain3D properties](#chain3d-properties), as its section explains. |
| `The 3D articulation was destroyed.` | Raised by [Articulation3D](#articulation3d), as its section explains. |
| `A 3D articulation needs the option "links", the links of its tree from the root down.` | Raised by `world:addArticulation`, as its section explains. |
| `A 3D articulation holds at most 64 "links", and it has <count>.` | Raised by `world:addArticulation`, as its section explains. |
| `The "substeps" of a 3D articulation go from 1 to 16, and its "iterations" from 1 to 64.` | Raised by `world:addArticulation`, as its section explains. |
| `The "parent" of a link of a 3D articulation is the number of a link listed before it, counting from one.` | Raised by `world:addArticulation`, as its section explains. |
| `The first link of a 3D articulation is its root, which has no "parent".` | Raised by `world:addArticulation`, as its section explains. |
| `Link <number> of a 3D articulation needs a "parent" listed before it, since only the first link is the root.` | Raised by `world:addArticulation`, as its section explains. |
| `The "parent" of a 3D articulation must be a live body of its world, which carries the root of the tree. A root that holds to the world needs no parent.` | Raised by `world:addArticulation`, as its section explains. |
| `The root of a 3D articulation that hangs from a "parent" needs a joint to it, such as "fixed", "revolute" or "spherical", instead of "free".` | Raised by `world:addArticulation`, as its section explains. |
| `The link of a 3D articulation belongs to the articulation. Change it through the articulation.` | Raised by `articulation:link`, as its section explains. |
| `Only the free root of a 3D articulation moves where the app places it. A root of another joint follows the world or its parent.` | Raised by `articulation:setRootTransform`, as its section explains. |
| `Only a revolute or prismatic joint of a 3D articulation has a position and a velocity of its own. Read a spherical joint with its rotation.` | Raised by `articulation:jointPosition`, as its section explains. |
| `Only a spherical joint of a 3D articulation has a rotation and an angular velocity of its own.` | Raised by `articulation:jointRotation`, as its section explains. |
| `The glTF physics was destroyed.` | Raised by [GltfPhysics3D](#gltfphysics3d), as its section explains. |
| `The collision filter <index> of the glTF file "<file>" names the collision system "<name>", which no category of "physics3d.categories" in "haylen.json" has. Add it there.` | Raised by `world:addGltf`, as its section explains. |
| `The 3D sense was destroyed.` | Raised by [Sight3D](#sight3d), as its section explains. |
| `The angle of a 3D sight must be a number of radians above 0 and at most two pi.` | Raised by `body:addSight`, as its section explains. |
| `The range of a 3D sight must be a finite number of meters above zero.` | Raised by `body:addSight`, as its section explains. |
| `The lose range of a 3D sight must be a finite number of meters at or above its range.` | Raised by `body:addSight`, as its section explains. |
| `The forward direction of a 3D sight must be a vector of finite numbers that is not zero.` | Raised by `body:addSight`, as its section explains. |
| `The range of a 3D hearing must be a finite number of meters above zero.` | Raised by `body:addHearing`, as its section explains. |
| `The occlusion of a 3D hearing must be a number from 0 to 1.` | Raised by `body:addHearing`, as its section explains. |
| `Only a dynamic 3D body takes forces.` | Raised by `body:applyForce`, as its section explains. |
| `The normal of the surface of water must be a vector of finite numbers that is not zero.` | Raised by `body:applyBuoyancy`, as its section explains. |
| `A 3D body moves to a transform over a time above zero seconds.` | Raised by `body:moveTo`, as its section explains. |
| `Only a dynamic 3D body has an inverse inertia.` | Raised by [Body3D properties](#body3d-properties), as its section explains. |
| `The top and bottom radii of a tapered cylinder must be finite numbers of zero or more, one of them above zero, which makes a cone.` | Raised by `physics3d.newTaperedCylinder`, as its section explains. |
| `The node <index> of the glTF file "<file>" has no mesh to make a collision shape of.` | Raised by `physics3d.newConvexHull`, as its section explains. |
| `The mesh of the node <index> of the glTF file "<file>" draws no triangles, so it makes no triangle mesh. Make a convex hull of it instead.` | Raised by `physics3d.newMesh`, as its section explains. |
| `The 3D physics joint was destroyed.` | Raised by [Joint3D](#joint3d), as its section explains. |
| `No 3D physics backend runs, so no 3D world can start. Take "haylen.physics3d.jolt" out of "engine.remove" in "haylen.json", or add a plugin with a backend of its own.` | The app removed the backend of the engine and brings no other. |
| `The 3D physics backend "<name>" simulates no joints.` | A call or an option needs a [capability](#physics3dcapabilitiesbackend) that the backend of the world does not offer. The end of the sentence says what the backend lacks. |
| `The 3D physics backend "<name>" that new worlds take is not registered. The registered backends are <names>.` | The `backend` of the `physics3d` section of `haylen.json` names a backend that no plugin adds. |
| `The key "physics3d" of "haylen.json" has the unknown key "<key>".` | The section has a key that it does not take. |
| `The key "physics3d" of "haylen.json" needs an object, not <value>.` | The section holds another value. |
| `The key "physics3d.<key>" of "haylen.json" needs <what it needs>, not <value>.` | A setting, the `backend` or a name of the `categories` holds a value of another type or out of its range, such as `The key "physics3d.threads" of "haylen.json" needs a whole number from 1 to 64, not 0.`. |
| `The key "physics3d.categories[<index>]" of "haylen.json" repeats the category "<name>", which an earlier item names.` | Two names of the `categories` are equal. The items count from 0. |
| `The value of "gravity" must be a vector of three finite numbers.` | The `gravity` of a world is not finite. |
| `The value of "<setting>" must be from <lowest> to <highest>.` | A setting of a world is out of its range, such as `threads` of 0. |
| `No 3D collision category is named "<name>". The categories of "physics3d.categories" in "haylen.json" are <names>.` | A `category` or a `mask` names a category that the section does not list. |
| `The app holds <count> live 3D physics worlds, the most at once. Destroy the worlds it no longer steps.` | The app made too many worlds. |
| `The 3D physics world holds "maxBodies" bodies already, rigid and soft together. Raise "maxBodies" in the "physics3d" section of "haylen.json" or in the options of the world, or destroy bodies it no longer needs.` | A world has no room for another soft body. |
| `Body transforms take positions of finite numbers within a billion kilometers of the origin and rotations that are not zero.` | The buffer of `world:writeTransforms` holds a place or a turn that is none. |
| `A step of a 3D physics world found more pairs of touching bodies than "maxBodyPairs" holds, so it left contacts out. Raise "maxBodyPairs" in the "physics3d" section of "haylen.json" or in the options of the world.` | Reported by `world:step` of a crowded world. |
| `A step of a 3D physics world found more contacts than "maxContactConstraints" holds, so it left contacts out. Raise "maxContactConstraints" in the "physics3d" section of "haylen.json" or in the options of the world.` | Reported by `world:step` of a crowded world. |
| `The shape of a 3D physics query was made by the 3D physics backend "<name>", and the world takes only shapes of its own backend "<name>".` | A query got a shape of another backend. |
| `The <value> of a 3D body must be a finite number.` | An option or a property of a body, such as its gravity scale, is not finite. |
| `The <value> of a 3D body must be a vector of three finite numbers.` | An option or a property of a body, such as its velocity, is not finite. |
| `The <value> of a 3D body must be a point of three finite numbers within a billion kilometers of the origin.` | The position or the center of mass of a body is not finite or too far away for the numbers of a step. |
| `The inertia of a 3D body must be a vector of three numbers from 1e-20 to 1e20.` | The inertia of a body has an axis of zero or less, or one that overflows the numbers of a step. |
| `The <value> of a 3D body must be a rotation, a quaternion of length one.` | The rotation of a body has no length or another length. |
| `The <velocity> of a 3D body is faster than its <option> of <limit>. Raise the <option> or give a slower velocity.` | A body got a velocity above its `maxLinearSpeed` or `maxAngularSpeed`. |
| `The mass of a 3D body must be a number from 1e-9 to 1e15 kilograms.` | The `mass` of a body is zero, negative, not finite or overflows the numbers of a step. |
| `A static 3D body never moves. Make it kinematic to move it to a transform.` | A static body moves to a transform. |
| `A 3D body floats for a time above zero seconds.` | The time of the buoyancy of a body is zero or less. |
| `Only a 3D body whose shape is a mutable compound has children of its own.` | A method of the children of a body ran on a body of another shape. |
| `A plane stands alone and is never the child of a mutable compound. Give the plane a body of its own.` | A plane joins a body as a child. |
| `The 3D body has no child <index>, since its children go from 1 to <count>.` | A method of the children of a body got an index past the last one. |
| `A dynamic 3D body keeps at least one child, since a body without a volume has no mass. Make the body static or kinematic first, or add another child before you remove this one.` | The last child of a dynamic body leaves it. |
| `The <value> must be a rotation, a quaternion of length one.` | The rotation of a child or of an offset of a shape has no length or another length. |
| `The <shape> was made by the 3D physics backend "<name>", and a shape takes only shapes of its own backend "<name>".` | A compound, a scaled shape or an offset shape takes a shape of another backend. |
| `The points of a convex hull take three numbers for each point.` | The numbers of `physics3d.newConvexHull` do not come in threes. |
| `The convex radius of a convex hull must be a finite number of zero or more.` | The `convexRadius` of a hull is negative or not finite. |
| `The points of a convex hull make no solid that the physics holds, such as points that nearly lie on one plane. Give it points that spread along every axis.` | The points of a hull are flat or on a line. |
| `A triangle mesh takes three numbers for each vertex, for up to <limit> vertices.` | The positions of a mesh do not come in threes, or there are too many. |
| `The positions of a triangle mesh must be finite numbers.` | A position of a mesh is not finite. |
| `A triangle of a triangle mesh names the vertex <index>, and the mesh has <count> vertices.` | The indices of a mesh pass its vertices. |
| `Item <index> of the heights of a heightfield must be a number.` | The list of heights holds another value. |
| `Item <index> of the holes of a heightfield must name a sample from 1 to <count>.` | The list of holes holds another value. |
| `The heights of a heightfield must be finite numbers. List the samples without collision in its holes.` | A height is not finite. |
| `A heightfield holds more samples than the physics takes in one shape. Split it into several bodies.` | A heightfield is too large. |
| `A <kind> holds up to <limit> children.` | A compound got too many children. |
| `A static compound nests more compounds inside each other than the physics takes. Flatten the children into fewer levels.` | A compound of compounds of compounds is too deep, and a mutable compound says the same of itself. |
| `The caps of a tapered capsule must not hold each other. Make it taller than the sum of its radii plus their difference, or make a sphere.` | A tapered capsule is too short for its radii. |
| `The normal of a plane must point somewhere, so it cannot be zero.` | The normal of a plane has no length. |
| `The distance of a plane must be a finite number.` | The distance of a plane is not finite. |
| `The scale of a scaled shape must not be zero on any axis.` | A scale of a shape is zero. |
| `The scale does not suit the shape it scales. Spheres and capsules take the same scale on every axis, cylinders the same scale on x and z, and the children of a compound the scales their own shapes take.` | A round shape is scaled unevenly. |
| `A <kind> of this size makes no shape that the physics holds.` | The size of a sphere, a box, a capsule, a cylinder or a plane is far too large or too small. A sphere names its radius. |
| `The scale makes no shape that the physics holds.` | A shape is scaled to a size that is far too large or too small. |
| `The offset of the center of mass makes no shape that the physics holds.` | The center of mass lies too far away. |
| `The <value> of a 3D joint must be a finite number of zero or more.` | A friction, a distance or another number of a joint is out of range. |
| `The <value> of a 3D joint must be a vector of three finite numbers.` | A point or an axis of a joint is not finite. |
| `The <value> of a 3D joint must point somewhere, so it cannot be zero.` | An axis of a joint has no length. |
| `The <value> of a 3D joint must be a rotation, a quaternion of length one.` | A frame or a target rotation of a joint has no length or another length. |
| `The break force and the break torque of a 3D joint must be finite numbers of zero or more.` | A `breakForce` or a `breakTorque` is negative or not finite. |
| `The limits of the angle of a 3D joint lie within half a turn, from -pi to pi radians.` | A limit of a hinge or of a turning axis is out of range. |
| `The limits of the length of a 3D joint must be zero or more.` | A limit of a distance joint or of a rope is negative. |
| `The half angle of the cone of a 3D joint must be from 0 to pi radians.` | The angle of a cone joint is out of range. |
| `The ratio of a 3D joint must be a finite number that is not zero.` | The ratio of a gear, a rack and pinion or a pulley is zero or not finite. |
| `The targets of the motor of a 3D joint must be finite numbers.` | A target of a motor is not finite. |
| `The max force and the max torque of the motor of a 3D joint must be zero or more.` | A limit of a motor is negative. |
| `The motor of a turning axis of a six degrees of freedom 3D joint takes no target position. Set the target rotation of the joint, which its motors of position drive toward.` | A turning axis of a joint got a target position. |
| `A 3D joint of the type "<type>" has no such motor. Hinges, sliders, paths and swing twist joints have a main motor, swing twist joints a swing motor, and six degrees of freedom joints a motor for each axis.` | A motor is set on a joint without it. |
| `A 3D joint takes both of its limits or neither.` | A joint got a lower limit without an upper one, or the other way around. |
| `The path fraction of a 3D joint must be from 0 to 1.` | The place along a path is out of range. |
| `The priority of a 3D joint must be zero or more.` | The priority of a joint is negative. |
| `The velocity steps and the position steps of a 3D joint must be from 0 to 255.` | A setting of the solver of a joint is out of range. |
| `The motor of a 3D joint in the state "position" drives through its spring, which needs a "frequency" above zero, or a "stiffness" or a "damping" above zero in the modes "stiffness" and "acceleration".` | The spring of a motor of position drives nothing. |
| `The motor of a path joint drives toward a share of its path, so its target position must be from 0 to 1.` | The motor of a path joint got a target outside the path. |
| `A 3D joint holds live bodies of its own world.` | `world:addJoint` got a body of another world or a destroyed one. |
| `The 3D physics world of the joint was destroyed.` | A joint is used after its world ended. |
| `The step height, floor distance, mass, strength, padding, recovery speed and predictive distance of a 3D character must be finite numbers of zero or more.` | An option of `world:addCharacter` is negative or not finite. |
| `The mass of a 3D character must be a number from 0 to 1e15 kilograms.` | The `mass` of a character is past the masses that a step holds. |
| `The "recoverySpeed" of a 3D character is the share of an overlap that a step resolves, from 0 to 1.` | The `recoverySpeed` of a character is out of range. |
| `The velocity of a 3D character must be a vector of finite numbers.` | The velocity of a character is not finite. |
| `The shape of a 3D character was made by the 3D physics backend "<name>", and the world takes only shapes of its own backend "<name>".` | A character got a shape of another backend. |
| `The velocity of a 3D rigid character must be a vector of finite numbers.` | The velocity of a rigid character is not finite. |
| `The drags, the density and the minimum distance of a 3D force field must be finite numbers of zero or more.` | An option or a property of a force field is negative or not finite. |
| `The time of a 3D force field must be a finite number.` | The time of the waves or of the noise of a force field is not finite. |
| `The flow map of a 3D force field takes two numbers for each place, the velocity along "x" and "z".` | The numbers of a flow map do not come in pairs. |
| `The "seed" of a fracture must be a whole number.` | The `seed` of a fracture is a fraction. |
| `A 3D fracture keeps at least one piece, so "maxPieces" must be above zero.` | The `maxPieces` of `world:addFracture` is zero. |
| `The "pieceLifetime" of a 3D fracture must be a number of seconds above zero, or infinity to keep the pieces.` | The `pieceLifetime` of `world:addFracture` is zero or less. |
| `The "minPieceSize" of a 3D fracture must be a finite number of meters of at least a millimeter.` | The `minPieceSize` of `world:addFracture` is too small. |
| `The "energy" that breaks a body must be a finite number of joules above zero.` | The `energy` of a breakable body is zero or less. |
| `A body breaks by 1 to <limit> "cuts".` | The `cuts` of a breakable body are out of range. |
| `Each piece of a body takes a solid shape of the backend of its world.` | A piece has a shape without a volume or of another backend. |
| `Each piece of a body takes a place of finite numbers and a rotation of length one.` | A piece has no valid place in its body. |
| `A 3D fracture shatters a body at a point of finite numbers.` | `fracture:shatter` got a point that is not finite. |
| `A shape is cut through a point of finite numbers.` | The point of a cut is not finite. |
| `A shape is cut by 1 to <limit> planes.` | The planes of a cut are out of range. |
| `A shape splits into 2 to <limit> pieces.` | The pieces of a split are out of range. |
| `A 3D grabber takes a body by a point of finite numbers.` | `grabber:grab` got a point that is not finite. |
| `A 3D grabber moves to a target of finite numbers.` | The target of a grabber is not finite. |
| `The senses of the 3D physics world were destroyed.` | A sight or a hearing is used after its world ended. |
| `The body of a 3D sight must be a live body of the world of its senses.` | The `body` of a sight is destroyed or of another world. |
| `The body of the 3D sight was destroyed.` | A sight is used after its body ended. |
| `The body of a 3D hearing must be a live body of the world of its senses.` | The `body` of a hearing is destroyed or of another world. |
| `The length of a ray cast must be a number of zero or more, or "math.huge" for a ray without end.` | The length of a ray cast is negative or not a number. |
| `The ray cast was destroyed.` | A ray cast is used after `destroy`. |
| `The shape cast was destroyed.` | A shape cast is used after `destroy`. |
| `The body that a shape cast moves with was destroyed. Destroy the shape cast with its body.` | A shape cast updates after its body went another way than `body:destroy()` and before the next step ends the cast. |
| `The ray batch holds no ray at that index.` | A method of a ray batch got an index past the last ray. |
| `The motors of a 3D ragdoll need a frequency above zero and a damping and a max torque of zero or more.` | The motors of a ragdoll got a value out of range. |
| `The app has no audio, so no sound occlusion can follow its voices. Keep the plugin "haylen.audio" in the "engine" section of "haylen.json".` | A sound occlusion is added to an app that removed the audio. |
| `A 3D sound occlusion ignores only live bodies of its world.` | A body that a sound occlusion ignores is destroyed or of another world. |
| `The 3D sound occlusion was destroyed.` | A sound occlusion is used after `destroy`. |
| `The 3D vehicle has no wheel at that place.` | A method of a vehicle got a wheel past the last one. |
| `The "up" and "forward" directions of a 3D vehicle must be vectors of length one that do not lie along one line.` | A direction of a vehicle has another length, or its `up` and its `forward` point along one line. |
| `The "steeringAxis" of a wheel of a 3D vehicle must be a finite direction that is not zero.` | The `steeringAxis` of a wheel has no length. |
| `Every wheel of a vehicle on tracks names its "track", "left" or "right".` | A `vehicleWheel3d` component of a tracked vehicle has no `track`. |
| `Each track of a vehicle on tracks has one wheel that the engine drives, marked "driven".` | No `vehicleWheel3d` component of a track is `driven`, or two are. |
| `Link <index> of a 3D articulation has a "<type>" joint, which takes no limits, damping or stiffness.` | A fixed or free joint of a link got an option of a joint that moves. |
| `Link <index> of a 3D articulation has a "swingLimit", which only a spherical joint takes.` | A joint of another type got a `swingLimit`. |
| `Link <index> of a 3D articulation has a "lower" limit above its "upper" limit.` | The limits of a link are the wrong way around. |
| `The 3D articulation has <count> links, so it has no link <index>, counting from one.` | A method of an articulation got a link past the last one. |
| `The <value> of a joint of a 3D articulation must be a finite number.` | A position, a velocity or a target of a joint is not finite. |
| `The <value> of a joint of a 3D articulation must be a quaternion of finite numbers and some length.` | The rotation or the target of a spherical joint has no length. |
| `The angular velocity of a joint of a 3D articulation must be a vector of finite numbers.` | The velocity of a spherical joint is not finite. |
| `The force on a link of a 3D articulation and its point must be vectors of finite numbers.` | A force on a link is not finite. |
| `The torque on a link of a 3D articulation must be a vector of finite numbers.` | A torque on a link is not finite. |
| `The <velocity> of the root of a 3D articulation must be a vector of finite numbers.` | The linear or the angular velocity of a root is not finite. |
| `The template of a 3D soft body was made by the 3D physics backend "<name>", and the world takes only templates of its own backend "<name>".` | `world:addSoftBody` got a template of another backend. |
| `The position of a 3D soft body must be a point of three finite numbers within a billion kilometers of the origin.` | The `position` of a soft body is not finite or lies too far away. |
| `The rotation of a 3D soft body must be a rotation, a quaternion of length one.` | The `rotation` of a soft body has another length. |
| `The iterations of a 3D soft body take 1 to <limit>.` | The `iterations` of a soft body are out of range. |
| `The pressure, linear damping, max linear speed, friction, restitution and vertex radius of a 3D soft body must be finite numbers of zero or more, and its gravity scale a finite number.` | An option of `world:addSoftBody` is out of range. |
| `The <value> of a 3D soft body must be a finite number of zero or more.` | A property of a soft body is out of range. The gravity scale also goes below zero. |
| `The velocities of the vertices of a 3D soft body must be finite numbers.` | The buffer of the velocities holds a number that is not finite. |
| `A 3D soft body moves its pinned vertices over a time above zero.` | The time of a move of the pinned vertices is zero or less. |
| `The targets of the pinned vertices of a 3D soft body take three finite numbers for each vertex.` | The targets are too few or not finite. |
| `The wind on a 3D soft body takes a finite air velocity and a drag and a time of zero or more.` | The wind on a soft body is out of range. |
| `The matrices of the skin of a 3D soft body take sixteen numbers for each joint, column by column.` | The buffer of the joints of a skinned soft body has another size. |
| `The <list> of a 3D soft body are a list of vertices, whole numbers from 1 on.` | A list of a template, such as its `edges` or its `faces`, is another value. |
| `Item <index> of the <list> of a 3D soft body must name a vertex as a whole number from 1 on.` | A list of a template holds another value. |
| `The <list> of a 3D soft body name a vertex past the last of its <count> vertices.` | A list of a template passes its vertices. |
| `The <list> of a 3D soft body join vertices at different places, and one of them joins two vertices at the same place.` | An edge of a template has no length. |
| `The vertices of a 3D soft body take three numbers for each vertex.` | The numbers of the `vertices` do not come in threes. |
| `A 3D soft body takes from 1 to <limit> vertices.` | A template got no vertices or too many. |
| `The <sides> of a 3D soft body take <least> to <limit>.` | The columns and rows of a cloth, or the vertices along a side of a box, are out of range. |
| `The width and height of a 3D cloth must be finite numbers above zero.` | A cloth has no size. |
| `A 3D rope runs between two different points with finite coordinates.` | The ends of a soft rope are at one place. |
| `The size of a 3D soft box must be finite and above zero along every axis.` | A soft box has no volume. |
| `The radius of a 3D soft sphere must be a finite number above zero.` | A soft sphere has no volume. |
| `The mass of a 3D soft body must be a finite number above zero.` | The `mass` of a template is zero or less. |
| `The stretch, shear, bend and volume compliance of a 3D soft body must be finite numbers of zero or more.` | A compliance of a template is out of range. |
| `The tether stretch of a 3D soft body is how much longer than at rest a tether lets a vertex go, so it is 1 or more.` | The stretch of the tethers of a template is below 1. |
| `The inverse binds of a 3D soft body take sixteen numbers for each joint, column by column.` | The inverse binds of a template have another size. |
| `The inverse binds of a 3D soft body must hold finite numbers.` | A number of the inverse binds is not finite. |
| `A skinned vertex of a 3D soft body names up to <limit> joints, with a weight for each joint.` | A skinned vertex has too many joints, or another number of weights. |
| `A skinned vertex of a 3D soft body takes a max distance and a back stop distance of zero or more and a back stop radius above zero.` | A distance of a skinned vertex is out of range. |
| `A skinned vertex of a 3D soft body follows at least one joint, by a weight above zero.` | Every weight of a skinned vertex is zero. |
| `The weights of a skinned vertex of a 3D soft body are zero or more, and each weight above zero names a joint that has an inverse bind.` | A skinned vertex names a joint past the inverse binds. |
| `The glTF file "<file>" has no scenes, so it has no scene <index>. Leave the scene out to take every node without a parent.` | The `scene` of `world:addGltf` is given for a file without scenes. |
| `The collision filter <index> of the glTF file "<file>" names collision systems, which take the categories of "physics3d.categories" in "haylen.json", and the physics was made without them. Give it the categories of the app.` | A file filters its collisions while the app lists no `categories`. |
