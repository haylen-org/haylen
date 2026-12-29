# 🧍 A character in 3D with a camera behind it

A character walks where the camera looks, climbs a ramp, steps onto stairs and jumps. Walk with WASD or the left stick, turn the camera with a drag or the right stick, and jump with Space or the bottom button of a gamepad.

```lua
local graphics3d = require('haylen.graphics3d')
local input = require('haylen.input')
local lighting3d = require('haylen.lighting3d')
local m = require('haylen.math')
local nodes3d = require('haylen.nodes3d')
local physics3d = require('haylen.physics3d')
local scene = require('haylen.scene')

input.loadActions({actions = {
    {name = 'move', type = 'vector', up = {'key:w'}, down = {'key:s'}, left = {'key:a'}, right = {'key:d'}, bindings = {{binding = 'stick:left', angularDeadZone = 0.26}}},
    {name = 'look', type = 'vector', bindings = {{binding = 'stick:right', curve = 1.8}}},
    {name = 'jump', type = 'button', bindings = {'key:space', 'button:south'}, buffer = 0.12},
}})

local Yard = {}

-- Adds a node that shows a box and holds the character up.
function Yard:addBlock(position, size, color, rotation)
    local node = self.tree:add({position = position, rotation = rotation})
    local mesh = graphics3d.newMesh(graphics3d.primitives.box({size = size}))
    graphics3d.setMesh(node:addComponent('mesh3d'), mesh, {graphics3d.newMaterial({baseColor = color, roughness = 0.9})})
    node:addComponent('body3d', {type = 'static', shape = 'box', size = size})
end

function Yard:load()
    self.physics = physics3d.world(scene.world(self))
    self.tree = nodes3d.tree(scene.world(self))
    self:addBlock(m.vec3(0, -0.5, 0), m.vec3(40, 1, 40), '#6FA352')
    self:addBlock(m.vec3(6, 0.6, -4), m.vec3(4, 0.4, 8), '#C9B28A', m.fromAxisAngle(m.right(), 0.35))
    for step = 1, 6 do
        self:addBlock(m.vec3(-6, step * 0.15, -step * 0.6), m.vec3(3, step * 0.3, 0.6), '#B08A6A')
    end

    -- The capsule is lifted by half its height, so the position of the hero is at its feet.
    local capsule = physics3d.newCapsule(1.8, 0.35)
    self.hero = self.physics:addCharacter({shape = physics3d.newCompound({{shape = capsule, position = {0, 0.9, 0}}}), position = {0, 0.1, 6}})
    self.model = self.tree:add({interpolate = true})
    local body = self.model:add({position = m.vec3(0, 0.9, 0)})
    local mesh = graphics3d.newMesh(graphics3d.primitives.capsule({radius = 0.35, height = 1.8}))
    graphics3d.setMesh(body:addComponent('mesh3d'), mesh, {graphics3d.newMaterial({baseColor = '#4AA3F0', roughness = 0.5})})

    self.view = graphics3d.renderWorld(scene.world(self))
    self.view.environment = lighting3d.newEnvironment({sky = 'atmosphere'})
    self.view:addLight({type = 'directional', intensity = 10, direction = m.vec3(0.3, -0.6, -0.7), castsShadows = true})
    self.camera = graphics3d.newCamera({position = m.vec3(0, 3, 12), target = m.vec3(0, 1.6, 6), clear = 'environment'})
    self.follow = graphics3d.newFollowControl(self.camera, {follow = self.model, distance = 6})
end

function Yard:fixedUpdate(seconds)
    -- Up on the stick walks away from the camera, whatever way the camera looks.
    local x, y = input.vector('move')
    local ahead, side = self.camera.forward, self.camera.right
    local walk = m.vec3(ahead.x, 0, ahead.z):normalized() * -y + m.vec3(side.x, 0, side.z):normalized() * x

    local rise = self.hero.velocity.y
    if self.hero.onGround and input.consumePress('jump') then
        rise = 5.5
    end
    self.hero.velocity = {walk.x * 5, rise, walk.z * 5}
    self.physics:step(seconds)
    self.model.position = self.hero.position
end

function Yard:lateUpdate(dt)
    -- The app gives the control only the turn, since the keys of the move belong to the hero.
    local rotate = m.vec2(0, 0)
    if input.mouseDown('left') then
        rotate = m.vec2(input.mouseDelta())
    end
    local stickX, stickY = input.vector('look')
    self.follow:update(dt, {rotate = rotate + m.vec2(stickX, stickY) * 600 * dt})
end

function Yard:render()
    graphics3d.render(self.view, self.camera)
end

scene.push(Yard)
```

- The character adds gravity to its own velocity, so the scene keeps `velocity.y` and changes `x` and `z`.
- The `angularDeadZone` lets a push that is nearly forward walk straight forward, as [sticks](../input/input.md#sticks) explains.
- In 3D the `y` axis points up, and a camera without a turn looks along negative `z`.
- A model of a file takes the place of the capsule with `assets.load('models/hero.glb'):instantiate(self.model)`.

Read more in the [physics guide](../3d/physics.md#characters), the [camera guide](../3d/cameras.md#camera-controls) and the [reference of `Character3D`](../lua-api/physics3d.md#character3d).
