# 🤖 Parts that move with clips and tweens in 3D

A robot made of parts waves with a clip, and Space makes it hop with a tween. A model of a file plays its own clips the same way.

```lua
local animation3d = require('haylen.animation3d')
local graphics3d = require('haylen.graphics3d')
local input = require('haylen.input')
local lighting3d = require('haylen.lighting3d')
local m = require('haylen.math')
local nodes3d = require('haylen.nodes3d')
local scene = require('haylen.scene')
local tween = require('haylen.tween')

input.loadActions({actions = {{name = 'hop', type = 'button', bindings = {'key:space', 'mouse:left', 'button:south'}}}})

local Workshop = {}

function Workshop:addPart(parent, name, position, size, color)
    local node = parent:add({name = name, position = position})
    local mesh = graphics3d.newMesh(graphics3d.primitives.box({size = size}))
    graphics3d.setMesh(node:addComponent('mesh3d'), mesh, {graphics3d.newMaterial({baseColor = color, roughness = 0.5})})
    return node
end

function Workshop:load()
    local tree = nodes3d.tree(scene.world(self))
    self:addPart(tree, 'ground', m.vec3(0, -0.1, 0), m.vec3(12, 0.2, 12), '#6FA352')
    self.robot = self:addPart(tree, 'robot', m.vec3(0, 0.6, 0), m.vec3(1, 1.2, 0.6), '#4AA3F0')
    self:addPart(self.robot, 'head', m.vec3(0, 1, 0), m.vec3(0.6, 0.6, 0.6), '#F0D8D0')

    -- The shoulder is an empty node, so the arm turns around its end instead of its middle.
    local shoulder = self.robot:add({name = 'shoulder', position = m.vec3(0.6, 0.5, 0)})
    self:addPart(shoulder, 'arm', m.vec3(0.4, 0, 0), m.vec3(0.8, 0.2, 0.2), '#2B4A73')

    -- A rotation takes four numbers for each key, the parts of its quaternion.
    local values = {}
    for _, angle in ipairs({0.2, 1.2, 0.2}) do
        local turn = m.fromAxisAngle(m.vec3(0, 0, 1), angle)
        table.move({turn.x, turn.y, turn.z, turn.w}, 1, 4, #values + 1, values)
    end
    local wave = animation3d.newClip({name = 'wave', tracks = {
        animation3d.newTrack({target = 'shoulder', property = 'rotation', type = 'quat', times = {0, 0.5, 1}, values = values}),
    }})
    self.animator = animation3d.animator(self.robot:addComponent('animator3d', {loop = 'loop'}))
    self.animator:addClip(wave)
    self.animator.clip = 'wave'

    self.view = graphics3d.renderWorld(scene.world(self))
    self.view.environment = lighting3d.newEnvironment({sky = 'atmosphere'})
    self.view:addLight({type = 'directional', intensity = 10, direction = m.vec3(0.3, -0.6, -0.7), castsShadows = true})
    self.camera = graphics3d.newCamera({position = m.vec3(0, 3, 7), target = m.vec3(0, 1, 0), clear = 'environment'})
end

function Workshop:update(dt)
    if input.pressed('hop') and not (self.hop and self.hop.playing) then
        self.hop = tween.to(self.robot, 0.3, {position = m.vec3(0, 1.8, 0)}, {ease = 'quadOut', loopMode = 'pingPong', repeatCount = 1, owner = self})
    end
end

function Workshop:render()
    graphics3d.render(self.view, self.camera)
end

scene.push(Workshop)
```

- The engine moves every animator of the world, so the scene updates none.
- A glTF file brings its nodes and its clips: `assets.load('models/hero.glb'):instantiate(tree)` returns a node whose `animator3d` holds them.

Read more in the [animation guide](../3d/animation.md#animators-on-nodes), the [models guide](../3d/models.md) and the [reference of `haylen.animation3d`](../lua-api/animation3d.md).
