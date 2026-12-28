# 🧱 A wall of crates and a ball that breaks it

A click throws a ball where the pointer is, and a wall of crates falls. The key R builds the wall again.

```lua
local graphics3d = require('haylen.graphics3d')
local input = require('haylen.input')
local lighting3d = require('haylen.lighting3d')
local m = require('haylen.math')
local nodes3d = require('haylen.nodes3d')
local physics3d = require('haylen.physics3d')
local scene = require('haylen.scene')

input.loadActions({actions = {{name = 'rebuild', type = 'button', bindings = {'key:r', 'button:north'}}}})

local Range = {}

function Range:load()
    self.physics = physics3d.world(scene.world(self), {interpolate = true})
    self.tree = nodes3d.tree(scene.world(self))

    -- One mesh and two materials serve every crate, so the wall draws in two calls.
    self.crate = graphics3d.newMesh(graphics3d.primitives.box({size = m.vec3(1, 1, 1)}))
    self.ball = graphics3d.newMesh(graphics3d.primitives.sphere({radius = 0.4}))
    self.woods = {graphics3d.newMaterial({baseColor = '#B8703A', roughness = 0.8}), graphics3d.newMaterial({baseColor = '#D89A4A', roughness = 0.8})}
    self.steel = graphics3d.newMaterial({baseColor = '#C9CED6', metallic = 1, roughness = 0.3})

    local size = m.vec3(60, 1, 60)
    local ground = graphics3d.newMesh(graphics3d.primitives.box({size = size}))
    self:addThing(ground, graphics3d.newMaterial({baseColor = '#6FA352', roughness = 0.9}), m.vec3(0, -0.5, 0), {type = 'static', shape = 'box', size = size})
    self.balls = {}
    self:build()

    self.view = graphics3d.renderWorld(scene.world(self))
    self.view.environment = lighting3d.newEnvironment({sky = 'atmosphere'})
    self.view:addLight({type = 'directional', intensity = 10, direction = m.vec3(0.3, -0.6, -0.7), castsShadows = true})
    self.camera = graphics3d.newCamera({position = m.vec3(6, 4, 13), target = m.vec3(0, 2, 0), clear = 'environment'})
end

-- A node with a body follows it by itself.
function Range:addThing(mesh, material, position, body)
    local node = self.tree:add({position = position})
    graphics3d.setMesh(node:addComponent('mesh3d'), mesh, {material})
    node:addComponent('body3d', body)
    return node
end

function Range:build()
    for _, node in ipairs(self.crates or {}) do
        node:destroy()
    end
    self.crates = {}
    for row = 0, 4 do
        for column = -3, 3 do
            local wood = self.woods[(row + column) % 2 + 1]
            table.insert(self.crates, self:addThing(self.crate, wood, m.vec3(column * 1.02, row + 0.5, 0), {shape = 'box', size = m.vec3(1, 1, 1)}))
        end
    end
end

-- A body made by hand starts with a speed, and the scene places its mesh.
function Range:throw(x, y)
    local ray = self.camera:ray(x, y)
    local body = self.physics:addBody({shape = physics3d.newSphere(0.4), position = ray.origin + ray.direction, linearVelocity = ray.direction * 28, mass = 400})
    table.insert(self.balls, {body = body, model = self.view:add({mesh = self.ball, materials = {self.steel}})})
end

function Range:update(dt)
    if input.mousePressed('left') then
        self:throw(input.mousePosition())
    elseif input.pressed('rebuild') then
        self:build()
    end
    for _, ball in ipairs(self.balls) do
        ball.model.transform = m.compose(ball.body:renderTransform())
    end
end

function Range:fixedUpdate(seconds)
    self.physics:step(seconds)
end

function Range:render()
    graphics3d.render(self.view, self.camera)
end

scene.push(Range)
```

- The component `body3d` builds its body after the update, so `physics3d.body(component)` returns `nil` until then. A thing that needs a speed at once takes a body of `world:addBody`, as the ball does.
- A body is `dynamic` unless its `type` says `'static'` or `'kinematic'`.

Read more in the [physics guide](../3d/physics.md) and the [reference of `haylen.physics3d`](../lua-api/physics3d.md).
