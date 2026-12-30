# 🧭 Gizmos

This guide explains the gizmos of Haylen: the transform gizmo that moves, rotates and scales a thing with handles around it, the view gizmo in a corner that shows how the camera turns and turns it to an axis, and the handles that plugins and apps add. It covers the modes and spaces, the size on the screen, snapping, the angles where an axis points at the eye, the mouse, touch, keyboards, gamepads and rays of the world, how the gizmo draws, and the C++ side.

## What a gizmo is

A transform gizmo is the tool of an editor that changes the position, rotation and scale of a thing, such as a crate in a level editor inside a game. It holds a transform, its target, and shows handles around it. The person grabs a handle and drags it, the gizmo changes its transform, and the app copies the transform to what it edits.

```lua
local graphics3d = require('haylen.graphics3d')
local m = require('haylen.math')
local nodes3d = require('haylen.nodes3d')
local scene = require('haylen.scene')

local world, camera, tree, crate, gizmo

scene.push({
    enter = function(self)
        world = graphics3d.renderWorld(scene.world(self))
        camera = graphics3d.newCamera({position = m.vec3(4, 3, 6), target = m.vec3(0, 0, 0)})
        tree = nodes3d.tree(scene.world(self))
        crate = tree:add({name = 'crate', position = m.vec3(0, 0.5, 0)})
        gizmo = graphics3d.newGizmo({world = world, position = crate.position})
    end,
    update = function(self, dt)
        if gizmo:update(camera, dt) then
            crate.position = gizmo.position
            crate.rotation = gizmo.rotation
            crate.scale = gizmo.scale
        end
    end,
    render = function()
        graphics3d.render(world, camera)
    end,
})
```

The function [`graphics3d.newGizmo(options)`](../lua-api/graphics3d.md#graphics3dnewgizmooptions) makes the gizmo, and the [reference](../lua-api/graphics3d.md#gizmo3d) lists every option. The gizmo draws into the render world that its `world` names, so the view of the camera shows it with the rest of the scene.

## Modes and handles

A gizmo shows the handles of one mode at a time:

| Mode | Handles | What a drag does |
| --- | --- | --- |
| `move` | An arrow along each axis, a square on the plane of each two axes and a dot at the center. | An arrow moves the target along its axis, a square on its plane and the dot across the view. |
| `rotate` | A ring around each axis and a larger ring around the view. | A ring turns the target around its axis, and the ring of the view around the line from the eye. |
| `scale` | A handle with a cube along each axis and a cube at the center. | A handle scales the target along its axis, and the cube at the center on every axis at once. |

Each handle has a name, such as `moveX`, `moveXY`, `moveView`, `rotateY`, `rotateView`, `scaleZ` or `scaleUniform`, which the properties `held`, `hovered` and `focus` report. The axes are red for `x`, green for `y` and blue for `z`, and the handles that follow the view are white. The handle that is held, under the pointer or picked by the keys turns yellow, and the other handles fade while one is held.

The option `modes` lists the modes a gizmo offers, and `moveAxes`, `rotateAxes` and `scaleAxes` hide the axes a mode does not need. A thing that slides on the ground moves along `x` and `z` alone:

```lua
local token = graphics3d.newGizmo({world = world, modes = {'move'}, moveAxes = {y = false}, viewMove = false})
```

The keys W, E and R show the move, rotate and scale modes, and `gizmo:nextMode()` or the north button of a gamepad shows the next one. An app on a phone shows its own bar of three buttons that set `gizmo.mode`, since a phone has no keys.

## World and local space

The axes of the handles run along the world or along the target. In `world` space the arrows always point along the axes of the world, so moving up is always moving up. In `local` space they turn with the target, so a car moves along the way it faces. The key T switches the space, as `gizmo.space = 'local'` does. Scaling always runs along the axes of the target, since a scale along the world would shear it.

## Size on the screen

The handles keep the same size on the screen at any distance, so a far tree and a near rock show the same gizmo. The option `size` is the length of an arrow in units of the destination, such as the design units of the screen. The gizmo measures the length of one unit at its position through the camera and builds its handles in meters from it in every frame.

## Snapping

Snapping rounds what a drag changes to steps: the meters of a grid for a move, the radians of an angle for a turn and the share of the scale for a scale. In the space of the world a move lands on the grid, and in local space it steps along the axes of the target from where the drag began. The option `snap` holds the steps, and `snapping` turns them on. Holding either Control turns snapping the other way while it is down, so a person snaps a free gizmo for one drag or frees a snapping one.

```lua
local gizmo = graphics3d.newGizmo({world = world, snap = {move = 0.5, rotate = math.rad(15), scale = 0.1}, snapping = true})
```

## Axes that point at the eye

An arrow that points straight at the eye shows as a dot, and a drag along it would jump far for a small move. A square seen from its edge shows as a line. So the gizmo fades each arrow and square as the view turns toward it, and hides it and takes it out of reach once it shows almost no length. The other handles always reach every direction, so no angle of the view loses a drag. A drag that starts while an axis still shows follows the plane through the axis that faces the eye, so it stays bounded when the view grows grazing.

A ring works the other way. A ring seen from the front turns by the angle the pointer makes around its center. A ring seen from its edge shows as a line, and an angle around its center means nothing there, so the gizmo turns it by the travel along the ring instead: one radian for each radius of travel. The keys and sticks always turn rings that way.

## Every device

The mouse and a finger grab a handle through the ray from the eye through their point, and a finger reaches farther, `touchHitRadius` instead of `hitRadius`, since a fingertip covers more of the screen. A press away from every handle goes to the app, so the same drag turns the camera there. The function `gizmo:press` returns whether the gizmo took the press:

```lua
local input = require('haylen.input')

if input.mousePressed('left') then
    local x, y = input.mousePosition()
    self.editing = gizmo:press(camera, x, y)
end
```

An app that turns its camera with an orbit control updates the control only while the gizmo drags nothing, so one drag never does both:

```lua
gizmo:update(camera, dt)
if not gizmo.dragging then
    orbit:update(dt)
end
```

A window may change while a handle is held, such as a phone that turns or a window that goes to full screen. The target then stays where it is, and the drag goes on from the first point that the pointer reports in the new window, so nothing jumps. An app that hands `gizmo:drag` the points itself tells it with the option `reported`, as the [input guide](../input/input.md#drags-while-the-window-changes) explains. The keys and sticks go on from the handle where the new window shows it.

The keys and gamepads pick a handle and steer it. Q or the west button of a gamepad picks the next handle, and the arrows, the pad and the left stick move it as a pointer would from its middle, at `steerSpeed` units each second. Releasing every steering key ends the drag.

A controller or a hand of XR points with a ray of the world. The table that `gizmo:update` takes accepts a `ray` in place of the `pointer`, and `press`, `drag` and `hit` take a `Ray3D` in place of a point, so the same drag follows the ray. The [controllers of a session](../xr/input.md#controllers-and-rays) hold the ray of each source of input in their list `rays`:

```lua
controllers:update(session, camera)
local aim = controllers.rays[1]
if aim then
    gizmo:update(camera, dt, {ray = aim.ray, down = input.controlDown('<xrRightHand>/trigger')})
end
```

Without an input table, `gizmo:update` reads the devices through the default bindings, the mouse or the first finger while the UI does not hold the pointer, the keys above and the first gamepad. The function `gizmo:readInput()` returns that table, so an app changes a part of it, such as the steering of its own action map, before it hands it over.

## How it draws

A gizmo draws its handles as meshes of its render world through the 3D renderer, in an unlit look that no light changes. Each piece draws twice: once among the surfaces of the world, where what stands in front of it hides it, and once faded in the overlay queue, so the part that a wall hides still shows through. Its meshes cast no shadow, and the raycasts of the world never meet them. The option `layers` gives them layers of their own, so a camera of the game leaves the gizmo out while a camera of the editor shows it. A still gizmo changes no instance, so a frame that draws what the frame before it drew allocates nothing.

## The view gizmo

The view gizmo sits in a corner of the view and shows the axes of the world as the camera sees them: a ball on a short line for each axis in its color, and a smaller, darker ball for each negative axis. A tap on a ball names the axis, and an orbit control turns to look from it at its target.

```lua
local graphics3d = require('haylen.graphics3d')
local input = require('haylen.input')
local m = require('haylen.math')
local scene = require('haylen.scene')

local axes = graphics3d.newViewGizmo({corner = 'topRight', size = 96})
local orbit = graphics3d.newOrbitControl(camera, {target = m.vec3(0, 0, 0)})

scene.push({
    update = function(self, dt)
        if input.mousePressed('left') then
            local side = axes:pick(camera, input.mousePosition())
            if side then
                orbit:lookFrom(side)
            end
        end
        orbit:update(dt)
    end,
    render = function()
        graphics3d.render(world, camera)
        axes:render(camera)
    end,
})
```

The function `axes:axes(camera)` returns where each ball lies on the screen, the farthest first, so the app writes the names of the axes with its own text over them. A finger reaches `touchReach` units around each ball.

## Handles of plugins and apps

A handle of a plugin or an app joins the gizmo next to its own, and the gizmo lays it out, reaches it and draws it with the same devices and the same look. A point handle drags one point, such as the range of a light or the end of a rope, across the view, along an axis or on a plane:

```lua
local range = gizmo:addPointHandle({name = 'lightRange', point = m.vec3(0, 0, 4), anchor = m.vec3(0, 0, 0), constraint = 'axis', direction = m.vec3(0, 0, 1), color = '#FFD24A'})

scene.push({
    update = function(self, dt)
        gizmo:update(camera, dt)
        light.range = range.point:distance(range.anchor)
    end,
})
```

A script makes a handle of any other shape with `gizmo:addHandle`, from a table of functions that answer what the gizmo asks a handle: how far a ray passes from it, where the keys grab it, how a drag starts, goes on and ends, and the pieces it draws. Each function gets a `GizmoContext`, which tells the mode, the place, the axes and the size of the gizmo and measures with the same geometry that the built-in handles use, so a scripted handle keeps its size on the screen and gives a finger the same reach. The handle below drags the range of a lamp along its `x` axis, with a dot at the end of the range:

```lua
local lamp = {position = m.vec3(0, 2, 0), range = 3}

local function tip()
    return lamp.position + m.right() * lamp.range
end

gizmo:addHandle({
    name = 'lampRange',
    modes = {'move'},
    distance = function(context, ray)
        return context:pointDistance(ray, tip())
    end,
    grabPoint = function(context)
        return context:project(tip())
    end,
    begin = function(context, ray)
        lamp.start, lamp.from = lamp.range, ray
    end,
    drag = function(context, ray)
        local travel = context:axisTravel(lamp.position, m.right(), lamp.from, ray)
        if travel then
            lamp.range = math.max(0.5, lamp.start + travel)
        end
        return travel ~= nil
    end,
    draw = function(context, state, opacity)
        local radius = 7 * context:unitLength(tip())
        local color = state == 'idle' and m.color(1, 0.84, 0.3, opacity) or m.color(1, 1, 1, opacity)
        return {{shape = 'sphere', transform = m.compose(tip(), m.quat(), m.vec3(radius, radius, radius)), color = color}}
    end,
})
```

The gizmo keeps the table of functions and its context with itself, so a table that refers back to the gizmo keeps nothing alive. The functions run inside the call of the gizmo that reached the handle, such as `gizmo:update` or `gizmo:press`, so an error in one of them raises from that call.

In C++, a handle is a class derived from `graphics::GizmoHandle` that `Gizmo::addHandle` takes. It measures how far a ray passes from what it shows, starts and follows a drag from a ray and adds the pieces it draws, lines, cones, cubes, spheres, rings and quads, which every drawer of a gizmo shows. The functions of `graphics::GizmoDrag` hold the math of the built-in handles, the travel along an axis or on a plane, the angle around a ring and the distance from a ray to a segment, a point or a ring, so a handle of a plugin works as the built-in ones do.

## Places that a script or a plugin keeps

In development, the [pick on the screen](../lua-api/debug.md#picking-on-the-screen) of the inspector selects an instance of a render world and shows a gizmo at its place. A drag sets the transform of the instance, which is right for an object that stands where the app put it. An object that something drives is different: a simulation of cars keeps where each car stands and gives its instance that place in every frame, so the next frame takes the edit back.

A source of picks solves it. It answers two questions for the instances that its owner drives:

- The function `place` tells where an instance stands: its `transform` and the matrix `parent` of the space that holds it, the space of the world without one. It returns nothing for an instance that it does not drive.
- The function `move` takes the transform that a drag leaves, in the space of the same parent, and changes what the owner keeps. A source without it shows the box of a selection without a gizmo, and the line of the inspector says why, so no edit ever lasts for one frame alone.

A script adds a source with [`graphics3d.addPickSource`](../lua-api/graphics3d.md#graphics3daddpicksourcename-source-options):

```lua
local graphics3d = require('haylen.graphics3d')
local m = require('haylen.math')

function Traffic:findCar(instance)
    for _, car in ipairs(self.cars) do
        if car.instance == instance then
            return car
        end
    end
end

function Traffic:enter()
    graphics3d.addPickSource('traffic', {
        place = function(instance)
            local car = self:findCar(instance)
            return car and {transform = m.compose({car.distance, 0, 0}), parent = car.lane.transform} or nil
        end,
        move = function(instance, transform)
            self:findCar(instance).distance = transform:column(4).x
        end,
    }, {owner = self})
end
```

The `mesh3d` component is a source too, which places the instances of nodes and moves their nodes, so a source of an app or a plugin works as the one of the engine does. The sources answer in the order of their names, and the first one that places an instance has it.

A plugin of any language adds a source through the service `haylen.graphics3d.PickSources3D` of the plugin contract, under a name and an owner. Its object follows the interface `haylen.graphics3d.PickSource3D` and hears of the instances by their handles of `haylen.graphics3d.RenderWorlds3D`. The mesh instances of a model answer as the one instance of the model. In place of a missing function, the placement says with `movable` whether a drag may move the instance:

```cpp
#include "haylen/3d/graphics/PickSource3DProvider.hpp"
#include "haylen/3d/graphics/PickSources3DClient.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/math/Mat4.hpp"

using Source = haylen::graphics3d::PickSource3DClient;

// The one car of a simulation, which stands on a lane at a distance from its start in meters.
class CarSource final : public haylen::graphics3d::PickSource3DProvider {
  public:
    CarSource(HaylenHandle value, const haylen::math::Mat4& space) : car(value), lane(space) {}

    Source::Placement place(HaylenHandle instance) override {
        if (instance != car) {
            return {};
        }

        return {.placed = true, .movable = true, .transform = haylen::math::Mat4::compose({distance, 0.0F, 0.0F}, {}, {1.0F, 1.0F, 1.0F}), .parent = lane};
    }
    void move(HaylenHandle, const haylen::math::Mat4& transform) override {
        distance = transform.getColumn(3).x;
    }

  private:
    HaylenHandle car;
    haylen::math::Mat4 lane;
    float distance = 0.0F;
};

HaylenHandle addCarSource(haylen::core::Engine& engine, CarSource& source, HaylenOwner owner) {
    return engine.getClient<haylen::graphics3d::PickSources3DClient>().add("traffic", source.getClient(), owner);
}
```

The plugin keeps the object while the source is added. The functions run on the frame thread, only in development and only while the inspector picks or shows a selection, so an app that ships never calls them.

## From C++

The gizmo itself, `graphics::Gizmo`, knows no dimension and no renderer. It sees the world through a `graphics::GizmoView`, a view-projection matrix and the area of the destination, lays out its handles into `graphics::GizmoPiece` values and leaves the drawing to its drawer. The class `graphics3d::Gizmo3D` draws it through the 3D renderer, and the inspector of the engine draws it over the things of 2D it picks, through `GizmoView::flat`, and over the mesh instances and the nodes of 3D it picks, through the camera of the view that draws them. A view offers its instances to the pick of the inspector while it draws on the screen, through `Renderer3D::setPicking`, and a [source of picks](#places-that-a-script-or-a-plugin-keeps), `Renderer3D::PickSource`, places and moves the instances that something else drives, as the `mesh3d` component places the instances of nodes as the transforms of their nodes.

<!-- example
void example(haylen::core::Engine& engine, const std::shared_ptr<haylen::graphics3d::RenderWorld3D>& world, const haylen::graphics3d::Camera3D& camera, haylen::graphics3d::MeshInstance3D crate, float deltaTime)
-->
```cpp
#include "haylen/3d/graphics/Gizmo3D.hpp"
#include "haylen/core/Engine.hpp"
#include "haylen/graphics/Viewport.hpp"
#include "haylen/input/Input.hpp"

haylen::graphics3d::Gizmo3D gizmo(engine.getGraphics(), {.modes = {.scale = false}, .space = haylen::graphics::Gizmo::Space::Local});
gizmo.setWorld(world);

const auto input = haylen::graphics::Gizmo::readInput(engine.getService<haylen::input::Input>(), {});
if (gizmo.update(camera, engine.getService<haylen::graphics::Viewport>().getVisibleRect(), input, deltaTime)) {
    const haylen::math::Transform3D& transform = gizmo.getGizmo().getTransform();
    world->setTransform(crate, transform.toMatrix());
}
```

The class `graphics3d::ViewGizmo3D` is the view gizmo, and `graphics3d::OrbitControl3D::lookFrom` turns an orbit to an axis.
