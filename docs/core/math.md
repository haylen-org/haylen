# 📏 Math

This guide explains the math types of Haylen and how they fit together, in two dimensions and in three. They all live in the one module `haylen.math`, and the [reference of `haylen.math`](../lua-api/math.md) lists every function with its options and errors. The axes, units and angles of each dimension are on its coordinates page: the [2D coordinates](../2d/coordinates.md) and the [3D coordinates](../3d/coordinates.md).

## Vectors in 2D

A [`Vec2`](../lua-api/math.md#vec2) carries two numbers, `x` and `y`. Like its 3D sibling, it holds a point, such as the position of a sprite, or a direction, such as a velocity or the offset from one point to another. The operators add, subtract and scale vectors, and the methods measure them.

A direction often comes from an angle. The function `m.fromAngle(radians, length)` builds the vector of an angle, and `vec:angle()` reads the angle of a vector back. Angles are in radians and grow clockwise on the screen, since the y axis of 2D points down.

```lua
local m = require('haylen.math')

local player = m.vec2(400, 300)
local enemy = m.vec2(520, 210)
local toward = (enemy - player):normalized()
local step = m.fromAngle(toward:angle(), 120)
print(player:distance(enemy), step:length()) -- 150.0 and close to 120
```

The method `vec:perpendicular()` turns a direction a quarter turn, which gives the normal of an edge, and `vec:rotated(radians)` turns it by any angle.

## Transforms in 2D

A [`Transform2D`](../lua-api/math.md#transform2d) moves, rotates, scales and skews points in one step. It is the transform of a camera, of a node and of a child placed inside a parent. The operator `*` chains two of them, so a child inside a parent is `parent * child`, and `transform:inverse()` maps the other way, such as from the screen back to the world.

```lua
local m = require('haylen.math')

local ship = m.transform2d({300, 200}, m.pi / 2)
local cannon = m.transform2d({50, 0})
local muzzle = (ship * cannon):apply({0, 0})
local back = (ship * cannon):inverse():apply(muzzle)
print(muzzle, back) -- close to Vec2(300.0, 250.0) and Vec2(0.0, 0.0)
```

The method `transform:apply(point)` places a point, while `transform:applyVector(vector)` turns and scales a direction without moving it.

## Rectangles and circles

A [`Rect2D`](../lua-api/math.md#rect2d) is a box that is not rotated, with its top left corner at `x`, `y`. It is the shape of hitboxes, of the visible area of a camera and of the bounds of a node. Its methods test points and other rectangles, and they grow, shrink and merge boxes. A [`Circle2D`](../lua-api/math.md#circle2d) has a `center` and a `radius`, and its method `intersects` tests it against another circle or a rectangle. A [`Segment2D`](../lua-api/math.md#segment2d) is the straight piece between two points, which finds its closest point and where it crosses another one.

```lua
local m = require('haylen.math')

local room = m.rect2d(0, 0, 800, 600)
local crate = m.rect2d(480, 280, 64, 64)
local blast = m.circle2d({400, 300}, 120)
print(room:contains(crate), crate:intersects(m.rect2d(500, 300, 10, 10)), blast:intersects(crate)) -- true true true
```

## Ray casts in 2D

A [`Ray2D`](../lua-api/math.md#ray2d) is a straight line from a point along a direction, which stops after its length. It casts against shapes with no physics world and reports where it first meets one: `ray:cast` takes a rectangle, a circle or a segment, and its other casts take a polygon, a chain or a list of segments, such as the walls of a level. A hit holds the point, the normal of the surface, the distance and the fraction of the ray, and a miss returns `nil`.

```lua
local m = require('haylen.math')

local door = m.rect2d(200, 100, 20, 80)
local hit = m.ray2dBetween({0, 140}, {400, 140}):cast(door)
if hit then
    print('The bolt stops at ' .. hit.point.x .. ', ' .. hit.point.y .. '.')
end
```

The method `ray:bounce` follows a ray as it bounces off a list of segments, which draws the path of a laser, and `ray:castFan` casts many rays over an angle, which finds what a guard sees.

## Polygons and outlines

A polygon is a list of points, and a shape is a list of outlines, where an outline wound the other way from the one around it is a hole. The table [`m.polygon`](../lua-api/math.md#polygon-operations) unites, subtracts, intersects, grows and simplifies shapes, such as a floor that joins rooms and halls or a hole that an explosion cuts into the ground. The table [`m.marchingSquares`](../lua-api/math.md#marching-squares) goes the other way: it traces the outlines of a field of numbers or of the pixels of an image, which gives a destructible terrain its collision.

```lua
local m = require('haylen.math')

local ground = {{0, 0}, {400, 0}, {400, 100}, {0, 100}}
local crater = {{180, -20}, {220, -20}, {220, 40}, {180, 40}}
local cut = m.polygon.subtract(ground, crater)
print(#cut, m.polygon.area(cut) < m.polygon.area(ground)) -- 1 true
```

## Curves in 2D

A [`Spline2D`](../lua-api/math.md#spline2d) is a smooth curve through or near control points, such as the path of an enemy, a rail or a road. It is measured by its length, so `spline:pointAtDistance` walks it at a steady speed whatever the spacing of its points, and `spline:sampleByDistance` places things along it at even steps.

```lua
local m = require('haylen.math')
local scene = require('haylen.scene')

local rail = m.spline2d({{0, 0}, {300, 0}, {300, 300}})
local traveled = 0

scene.push({
    update = function(self, dt)
        traveled = math.min(traveled + 80 * dt, rail.length)
        self.cart = rail:pointAtDistance(traveled)
    end,
})
```

## Easing and springs

Motion looks natural when it starts and stops softly. An [easing curve](../lua-api/math.md#easing) maps progress from `0` to `1` to eased progress, and the tweens, the scene transitions and the particles take the same curves that `m.ease` takes. A [`Spring`](../lua-api/math.md#spring) follows a target that moves, such as a camera behind a player or a health bar that drains, and settles on it without going past it.

```lua
local m = require('haylen.math')
local scene = require('haylen.scene')

local health = m.newSpring(100, 0.25)

scene.push({
    update = function(self, dt)
        self.health = self.health or 100
        self.shown = health:update(self.health, dt)
    end,
    ui = function(self)
        self.glow = m.ease('quadOut', self.shown / 100)
    end,
})
```

The [random numbers, noise and sampling](../lua-api/math.md#random) of `haylen.math` serve both dimensions: a seeded `Random`, the noise of [`Noise2D`](../lua-api/math.md#noise2d), Poisson disk sampling in 2D and 3D, shuffle bags and weighted choices. The 3D noise and random points follow below.

## Vectors in 3D

A `Vec3` carries three numbers, `x`, `y` and `z`. The same type holds two different ideas:

- A point is a place, such as the position of a character or the corner of a box.
- A direction is a way to go, often with a length, such as a velocity, a normal or the offset from one point to another.

The difference between two points is a direction, and a point plus a direction is another point. A `Vec4` adds a fourth number, `w`, which tells the two ideas apart when a matrix moves them: a point has `w` of `1` and moves with a translation, while a direction has `w` of `0` and only turns.

```lua
local m = require('haylen.math')

local player = m.vec3(0, 0, 0)
local enemy = m.vec3(3, 0, -4)
local offset = enemy - player
print(offset:length()) -- 5.0

local asPoint = m.vec4(enemy, 1)
local asDirection = m.vec4(offset, 0)
print(asPoint.w, asDirection.w) -- 1.0 0.0
```

A `Vec3` holds each number in 32 bits, which keeps the millimeters within some kilometers of zero and loses them beyond. A [`DVec3`](../lua-api/math.md#dvec3) holds the three numbers in 64 bits, for the places of a world of many kilometers. The world keeps such a place as a `DVec3`, and what draws or moves near the player is a `Vec3` relative to an [origin](../3d/world-cells.md#worlds-of-many-kilometers) near it.

```lua
local m = require('haylen.math')

local origin = m.dvec3(4000000, 0, 0)
local lighthouse = m.dvec3(4000012.25, 0, -30)
print((lighthouse - origin):toVec3()) -- Vec3(12.25, 0.0, -30.0)
```

## Dot and cross products

Two products answer most questions about directions. The dot product tells how much two directions agree: for directions of length one it is the cosine of the angle between them, so it is positive in front, zero to the side and negative behind. The cross product returns a direction at a right angle to both, by the right hand, such as the normal of a triangle from two of its edges.

```lua
local m = require('haylen.math')

local facing = m.forward()
local toEnemy = (m.vec3(1, 0, -5) - m.vec3(0, 0, 0)):normalized()
local inFront = facing:dot(toEnemy) > 0

local a, b, c = m.vec3(0, 0, 0), m.vec3(1, 0, 0), m.vec3(0, 0, -1)
local normal = (b - a):cross(c - a):normalized()
print(inFront, normal) -- true Vec3(0.0, 1.0, 0.0)
```

## Directions that must exist

Many operations need a direction: normalizing a vector, projecting onto another vector or aiming along one. A vector of length zero has no direction, and neither has a vector with an infinite component or one that is not a number. The engine never makes up a direction for them. It raises an error that says what was wrong, so a mistake shows where it happens instead of turning into a wrong result later. When a zero vector is a normal case, such as the input of a stick at rest, check it first.

```lua
local m = require('haylen.math')

local function moveDirection(input)
    if input:isZero() then
        return nil
    end
    return input:normalized()
end

print(moveDirection(m.vec3()), moveDirection(m.vec3(0, 0, -2))) -- nil Vec3(0.0, 0.0, -1.0)
print(pcall(m.vec3().normalized, m.vec3())) -- false ...: The vector has no direction, because its length is zero.
```

## Matrices

A matrix moves vectors from one space to another. A `Mat4` holds a whole placement, a turn, a scale and a move, and it also holds what a camera does: the view, which moves the world in front of the camera, and the projection, which squeezes what the camera sees into the box of the screen. Matrices apply from right to left, so `projection * view * model` places a point of a model in the world, then in front of the camera, then on the screen. The functions `m.compose`, `m.lookAt` and `m.perspective` build the three.

```lua
local m = require('haylen.math')

local model = m.compose({2, 0, -6}, m.fromAxisAngle(m.up(), 0.3))
local view = m.lookAt({0, 1.7, 0}, {2, 0, -6})
local projection = m.perspective({fieldOfView = m.radians(60), aspect = 16 / 9})
local onScreen = (projection * view * model):apply({0, 0, 0})
print(onScreen.x, onScreen.y) -- the center of the model, from -1 to 1 across the view
```

A matrix maps a point and a direction differently. The method `apply` moves a point, translation included, while `applyVector` only turns and scales a direction. Normals need the normal matrix of `normalMatrix`, which keeps them at right angles to a surface that a matrix stretches.

An inverse undoes a matrix, which turns a point of the screen back into the world. A matrix that squashes space onto a plane or a line has no inverse, and asking for one raises an error instead of returning numbers that mean nothing. A `Mat3` holds the turn and scale alone, such as the normal matrix or the linear part of a placement.

## Rotations

A `Quat` holds a rotation in four numbers. It combines with another rotation by multiplying, interpolates smoothly with `slerp` and never locks, so it is the form that the engine keeps and passes. Build one from the form that suits the task:

- An axis and an angle, with `m.fromAxisAngle`, such as a wheel that spins around its axle.
- Euler angles, with `m.fromEuler`, three turns in a named order, such as the yaw, pitch and roll of a camera that a person controls.
- Two directions, with `m.rotationBetween`, such as a foot that tilts to the slope under it.
- A direction to look along, with `m.lookRotation`, such as a turret that aims at its target.

Euler angles are easy to read but have poles: when the middle turn reaches a quarter turn, the outer and inner turns spin around the same axis and one angle is lost. Keep the rotation of an object as a `Quat`, and turn it into Euler angles only to show or edit them.

```lua
local m = require('haylen.math')

local current = m.quat()
local target = m.lookRotation({1, 0, -1})
for frame = 1, 10 do
    current = current:slerp(target, 0.2)
end
print(current:angleTo(target) < 0.1) -- true
```

## Transforms in 3D

A `Transform3D` holds a placement as its three parts: a position, a rotation and a scale. The parts are easy to read, to edit and to animate, so a transform is the form that an object keeps, while a matrix is the form that drawing and the GPU take. A child placed in a parent combines as `parent * child`, which lands the child where the parent puts it.

```lua
local m = require('haylen.math')

local ship = m.transform3d({0, 10, 0}, m.fromAxisAngle(m.up(), 0.5))
local cannon = m.transform3d({1.5, 0.2, -2})
local muzzle = (ship * cannon):apply({0, 0, -1})
print(muzzle) -- the tip of the cannon in the world
```

Parts cannot hold everything a chain of matrices holds. When a parent scales its axes by different amounts and a child turns inside it, the child would be sheared, slanted along an axis, and a position, a rotation and a scale cannot slant. So such a chain multiplies the matrices of `transform:matrix()` instead, which keep the shear. The same holds for undoing a transform: `transform:applyInverse` undoes any scale exactly, while `transform:inverse` needs a scale of the same size on every axis, which may mirror some of them.

A skinned mesh, whose vertices follow the joints of a skeleton, blends the placements of several joints for each vertex. Blending matrices pinches the mesh where a joint twists, such as a wrist, so `DualQuat` holds the rotation and translation of a joint in a form that blends without that loss.

## Shapes and ray casts in 3D

The shapes of 3D stand for the room that things take, and each suits its own task:

- A `Box3D` lines up with the axes. It is the cheapest shape to test, so it bounds models, levels and anything that culling and spatial searches sort.
- An `Obb3D` is a box that turns with its object, such as a car or a crate, and fits it more tightly than a box along the axes.
- A `Sphere3D` has no direction at all, so it suits blasts, ranges and objects that roll.
- A `Capsule3D` is a segment with a radius, the usual body of a character, since it slides along walls and steps over edges.
- A `Triangle3D` is a piece of a mesh, and a `Plane3D` is the ground or a wall without an end.

A `Ray3D` asks what lies along a line, such as what the player aims at or how far the ground is below a foot. Its cast returns the nearest hit with its point, normal, distance and the fraction of the ray that the distance covers. A ray never slips between two triangles that share an edge, so a ray cast against a mesh finds the surface even through the seams of its triangles. The overlap tests answer whether two shapes touch, and the closest points tell where they come nearest.

```lua
local m = require('haylen.math')

local foot = m.ray3d({3, 1, -2}, -m.up(), 2)
local ground = m.triangle3d({0, 0, 0}, {0, 0, -10}, {10, 0, 0})
local hit = foot:cast(ground)
print(hit and hit.distance) -- 1.0, so the foot stands one meter above the ground
```

Picking finds what the person points at. The function `m.ray3dFromView` turns a point of the view into the ray that the camera sees through it, built for the range and direction of depth of the projection, and casting that ray finds the nearest thing under the pointer.

```lua
local m = require('haylen.math')

local camera = m.perspective({aspect = 16 / 9}) * m.lookAt({0, 6, 12}, {0, 0, 0})
local crate = m.box3d({-1, 0, -1}, {1, 2, 1})
local underPointer = m.ray3dFromView(camera, {0.05, -0.1})
print(underPointer:cast(crate) ~= nil) -- true when the pointer is over the crate
```

A `Frustum3D` is the space that a camera sees, which `m.frustum3d` builds from the view and the projection of the camera. Culling skips the objects whose bounds lie outside it, which saves the work of drawing them. The test is conservative: it never calls a shape outside that reaches inside, so nothing that the camera sees disappears, and it allows a little room past each plane so a shape that rests on one is never cut by rounding.

## Curves in 3D

A curve in 3D gives a smooth way through space from a few points, such as the rail of a coaster, the center of a road, a tube or the track that a camera follows. A `Spline3D` holds one, and its kind decides how the points shape it:

- A linear curve runs straight from point to point, for paths of corners.
- A Catmull-Rom curve passes through every point, which suits paths that a person places by hand. Its `alpha` picks how it spaces itself between points: the centripetal default never loops or cusps inside a segment, while `0` and `1` give the uniform and the chordal curves, and its `tension` tightens it toward straight lines.
- A Bezier curve passes through every third point, or every second for a quadratic one, and bends toward the points between, which is how drawing tools shape curves.
- A B-spline stays inside its points without passing through them and is the smoothest of all.
- A NURBS curve gives each point a weight and takes knots of its own, which draws circles and other conics exactly, the form that design tools exchange.

Every kind becomes a NURBS curve inside, so one exact evaluation gives the points, the velocity and the acceleration of all of them. A curve also measures its own length, so `pointAtDistance` walks it at an even speed whatever its parameter does, `closestPoint` snaps something to it, and `distanceAtParameter` tells the distance of the snapped point, from which it goes on.

```lua
local m = require('haylen.math')

local track = m.spline3d({{0, 0, 0}, {20, 4, -10}, {40, 0, -10}, {60, 2, 0}})
local cart = track:pointAtDistance(25)
local snapped = track:closestPoint({18, 6, -9})
local further = track:pointAtDistance(track:distanceAtParameter(snapped.t) + 2)
print(cart, snapped.distance, further)
```

A tube, a ribbon or a camera on a rail needs more than the direction of travel: it needs a frame, which also says where up is along the way. The frames of `spline:frames` carry their normal along the curve by parallel transport, which turns it only as much as the curve turns, so a tube never twists on its own. A path of several curves, `CurvePath3D`, walks them one after another as one length and tells how smoothly each pair joins, so a road made of straight pieces and bends keeps one distance from start to end.

```lua
local m = require('haylen.math')

local straight = m.spline3d({{0, 0, 0}, {10, 0, 0}}, {kind = 'linear'})
local bend = m.spline3d({{10, 0, 0}, {15, 0, 0}, {15, 0, -5}, {15, 0, -10}}, {kind = 'bezier'})
local road = m.curvePath3d({straight, bend})
for _, frame in ipairs(road:frames(12)) do
    print(frame.position, frame.normal)
end
```

Circles and ellipses are conics, so a NURBS curve draws them exactly, and `m.ellipse3d`, `m.arc3d` and `m.arcThrough3d` build those curves from a center and axes, from a start turned around a normal or from three points. They are splines like any other, so a road joins its straight pieces and its bends into one path whose joins keep their direction.

Some curves come from a formula rather than from points, such as the coil of a spring, a spiral staircase or a knot. A `ParametricCurve3D` holds one, from `m.helix`, `m.torusKnot` or `m.lissajous3d`, and it measures, walks and frames itself as a spline does. Its points come out in one call with `curve:sample`, which suits building the mesh of a tube or placing many lights along a coil. Code in C++ makes a parametric curve of any formula that gives the point and its derivatives.

```lua
local m = require('haylen.math')

local coil = m.helix({radius = 0.5, pitch = 0.1, turns = 12})
local ring = m.arc3d({0, 0, 0}, {3, 0, 0}, m.up(), 2 * math.pi)
print(#coil:sample(400), ring.closed) -- 400 true
```

NURBS also make surfaces and volumes. A `NurbsSurface` spreads a grid of points into a smooth sheet with a normal at every place, such as a hull or a patch of terrain, and a `NurbsVolume` bends the space of a block, such as a lattice that deforms a model inside it.

## Batches

A scene of thousands of objects repeats the same small math for each of them every frame: it places each object under its parent and skips each one that the camera cannot see. Doing that one value at a time spends most of the time on the calls themselves. The batches do the whole list in one call and compute four numbers at once with the vector instructions of the processor: SSE2 on x64, Neon on ARM and the SIMD of WebAssembly on the web, which every browser that runs Haylen has. A processor without them takes the same loops one number at a time.

A batch adds and multiplies in the same order as the math of one value, so its results match within rounding, and its culling keeps exactly the boxes that the frustum classifies as not outside. The batches of the matrices live in `m.matrixBatch`, and `frustum:cull` culls a list of boxes. The command `haylen engine bench --suite algorithms` times each batch against the same work done one value at a time.

```lua
local m = require('haylen.math')

local camera = m.frustum3d(m.perspective({farPlane = 300}) * m.lookAt({0, 20, 40}, {0, 0, 0}))
local trees = {}
for index = 1, 500 do
    trees[index] = m.box3dFromCenter({(index % 25) * 8 - 100, 3, -(index // 25) * 8}, {2, 6, 2})
end

print(#camera:cull(trees), 'trees to draw on', m.matrixBatch.instructions)
```

## Spherical coordinates

A point around a center often reads better as a distance and two angles than as `x`, `y` and `z`. A camera that orbits a target keeps its distance while the person drags its angles, and a sun moves across the sky by its height and its heading. A `Spherical` holds such a point, and a `Cylindrical` holds one by its distance from the up axis, its angle and its height, which suits towers, carousels and spirals. The [coordinates page](../3d/coordinates.md#spherical-and-cylindrical-coordinates) shows which way the angles run.

```lua
local m = require('haylen.math')

local orbit = m.spherical(m.vec3(0, 4, 8))
orbit.azimuth = orbit.azimuth + 0.1
orbit.polar = m.clamp(orbit.polar, 0.1, m.pi - 0.1)
local eye = orbit:vector()
print(eye:length()) -- the same distance from the target
```

## Spherical harmonics

The light that reaches a point from every direction, such as the sky over a field, changes slowly from one direction to the next. Spherical harmonics hold such light in a few numbers: nine of them for each color channel keep its broad shape, the bright side and the dark side, without its sharp details. That is the light of an ambient sky, of a light probe or of what an AR session estimates around the device, and the renderer reads it in a few operations.

Gather the light into `SphericalHarmonics` from a cubemap, from a panorama or one direction at a time, then `convolveLambert` turns it into the irradiance, the light that a matte surface facing each direction receives. Harmonics add and blend, so the light between two probes is a blend of theirs.

```lua
local m = require('haylen.math')

local sky = m.sphericalHarmonics()
sky:projectDirection(m.up(), {0.5, 0.7, 1.0}, 2 * math.pi)
sky:projectDirection(-m.up(), {0.3, 0.25, 0.2}, 2 * math.pi)
local irradiance = sky:convolveLambert()
print(irradiance:evaluate(m.up()), irradiance:evaluate(m.right()))
```

## Noise and random points

Noise gives values that change smoothly from one point to the next, which shapes caves, clouds, terrain and the textures of 3D surfaces. A `Noise3D` samples it in three dimensions, or in four, where the fourth often runs with time so a pattern changes in place. Perlin and simplex noise are gradient noise, smooth hills of values, and value noise is softer and blockier. Worley noise, from `noise:cellular`, measures the distance to scattered points, which draws cells, stones and crystals. A fractal sums octaves of a noise at rising frequencies: plain fBm for rolling terrain, billows for clouds, ridges for mountain crests and ping-pong for bands. Warping the point before sampling bends any pattern into marble or smoke.

```lua
local m = require('haylen.math')

local noise = m.noise3d(12)
local function isRock(x, y, z)
    return noise:fractal(x / 16, y / 16, z / 16, {octaves = 4}) > 0.1
end

print(isRock(3, -8, 20))
```

A `Random` also draws points of 3D shapes: inside or on a sphere, in a cone of directions and inside a box. A random direction is a point on a sphere of radius `1`, and the spread of a shot or the sparks of a fountain is a cone. To spread things evenly without clumps, `m.poissonDisk3d` places points that keep a distance from each other through a box, which suits trees, rocks and stars.

```lua
local m = require('haylen.math')

local random = m.random(9)
local sparks = {}
for index = 1, 20 do
    sparks[index] = random:inCone(m.up(), m.radians(25)) * random:range(4, 8)
end

local rocks = m.poissonDisk3d({volume = m.box3d({0, 0, 0}, {40, 2, 40}), minimumDistance = 5, random = random})
print(#sparks, #rocks > 0)
```

## Planes

A `Plane3D` splits space into a front side and a back side, such as the ground, a wall or the surface of water. Its signed distance tells on which side a point lies and how far, and its closest point drops a point onto it. A plane in the space of a camera also clips a projection with `obliqueNearPlane`, which draws only what lies behind a mirror or a portal.

```lua
local m = require('haylen.math')

local water = m.plane3d(m.up(), 0.5)
local swimmer = m.vec3(3, 0.2, -1)
print(water:signedDistance(swimmer) < 0, water:closestPoint(swimmer)) -- true Vec3(3.0, 0.5, -1.0)
```

## Comparing with tolerance

Float numbers round, so two results that should be equal often differ in their last digits. Compare them with `approximately`, which accepts a tolerance relative to the size of the numbers, and keep `==` for values that were copied, not computed.

```lua
local m = require('haylen.math')

local measured = m.vec3(1.0000001, 2, 3)
print(measured == m.vec3(1, 2, 3), measured:approximately({1, 2, 3})) -- false true
```

## The same result on every platform

The sine, the cosine, the arcsines, the arctangent, the exponential, the power and the logarithm of the C library may differ in their last bit from one system to another, while the functions `m.sin`, `m.cos`, `m.asin`, `m.acos`, `m.atan2`, `m.exp`, `m.pow` and `m.log`, `math::Math::sin`, `cos`, `asin`, `acos`, `atan2`, `exp`, `pow` and `log` in C++, give the same number on every platform. The engine computes with them whatever feeds its physics in 2D and 3D, the paths of navigation meshes, curves and splines, response curves, the poses of skeletons, the places of nodes, every easing curve, the motions of tweens, the angles and rotations of vectors and the blends and angles of quaternions, so a world steps to the same state everywhere and a tween of a simulation writes the same values on every machine, as the [physics guide](../3d/physics.md#determinism) explains. A game whose players step one world on different devices computes what it feeds the world with them too.

```lua
local m = require('haylen.math')

local angle = 0.8
local wind = m.vec3(m.cos(angle), 0, m.sin(angle)) * 12
```
