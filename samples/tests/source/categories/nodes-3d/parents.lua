-- Parents and transforms: a tower crane made of 3D nodes, whose turret, trolley and hook move by their local transforms while their children follow through the world transforms. The hook can keep its own turn and size, the crate moves under the hook keeping its place in the world or its local transform, a lamp at the tip looks at the crate, and a tween drops the crate to the ground.
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local nodes3d = require('haylen.nodes3d')
local tween = require('haylen.tween')
local ui = require('haylen.ui')

local NodeMeshes = require('categories.animation-3d.node-meshes')
local Results = require('harness.results')
local Stage3D = require('harness.stage3d')
local Test = require('harness.test')
local parts = require('categories.animation-3d.parts')
local shapes = require('categories.graphics-3d.shapes')

local Parents = haylen.class('Parents3D', Stage3D)

Parents.yaw = math.rad(-35)
Parents.pitch = math.rad(22)

-- The height of the crate, how close the hook must come to take it, and how long it falls.
Parents.crateSize = 0.5
Parents.reach = 0.45
Parents.fallTime = 0.7

function Parents:enter()
    self.tree = nodes3d.newTree()
    self.results = Results(self.entry.code)
    self.turn = 30
    self.run = 2.2
    self.rope = 2.6
    self.size = 1
    self.ownTurn = true
    self.keepWorld = true

    local world = self:renderWorld()
    self.meshes = NodeMeshes(world)
    world:add({mesh = shapes.floor(14), materials = {parts.material('grass')}})
    self:build()

    self.spot = world:addLight({type = 'spot', color = parts.colors.sun, intensity = 40, range = 8, outerConeAngle = 0.5, innerConeAngle = 0.3})
    self.rope3d = world:add({mesh = parts.cylinder(), materials = {parts.material('ink')}, castsShadows = false})

    -- The crate starts on the ground under the hook, which takes it at once, keeping its place in the world.
    self:apply()
    local below = self.hook.worldPosition
    self.crate.worldPosition = m.vec3(below.x, Parents.crateSize / 2, below.z)
    self:pick()

    self:addHandle({id = 'crane', text = 'Crane', color = Test.green, box = m.box({-2, 0, -2}, {2, 0, 2}), get = function() return self.crane.position end, set = function(point) self.crane.position = m.vec3(point.x, 0, point.z) end})
    self.orbit:frame(m.box({-4, 0, -4}, {4, 4.2, 4}))

    self:frame({
        hint = 'Each part of the crane is a child of the part it rides on, so it moves by its local transform and its children follow. Lower the hook onto the crate and pick it up, with its place in the world kept or its local transform kept, and drop it: a tween moves its world position to the ground.',
        code = self:source(),
        controls = {
            ui.formField{label = 'Turn of the turret (degrees)', ui.slider{id = 'turn', min = -180, max = 180, step = 5, value = self.turn, showValue = true, onChange = function(event) self:change('turn', event.value) end}},
            ui.formField{label = 'Run of the trolley (m)', ui.slider{id = 'run', min = 0.6, max = 3.2, step = 0.05, value = self.run, showValue = true, decimals = 2, onChange = function(event) self:change('run', event.value) end}},
            ui.formField{label = 'Rope (m)', ui.slider{id = 'rope', min = 0.3, max = 3.4, step = 0.05, value = self.rope, showValue = true, decimals = 2, onChange = function(event) self:change('rope', event.value) end}},
            ui.formField{label = 'Size of the crane', ui.slider{id = 'size', min = 0.6, max = 1.4, step = 0.05, value = self.size, showValue = true, decimals = 2, onChange = function(event) self:change('size', event.value) end}},
            ui.toggle{id = 'ownTurn', text = 'The hook keeps its own turn and size', checked = self.ownTurn, onChange = function(event) self:change('ownTurn', event.checked) end},
            ui.toggle{id = 'keepWorld', text = 'Keep the place in the world', checked = self.keepWorld, onChange = function(event) self:change('keepWorld', event.checked) end},
            ui.button{id = 'carry', text = 'Pick up or drop the crate', onClick = function() self:carry() end},
        },
    })
end

-- The crane as a tree: each part a child of the one it rides on, with the meshes in the space of each node.
function Parents:build()
    local block, rod, ball = shapes.box(1), parts.cylinder(), shapes.sphere(1)
    local yellow, ink, cream, wood = parts.material('sun'), parts.material('ink'), parts.material('cream'), parts.material('wood')
    self.crane = self.tree:add({name = 'Crane', position = m.vec3(-0.5, 0, -0.5)})
    self.turret = self.crane:add({name = 'Turret', position = m.vec3(0, 0.3, 0)})
    self.boom = self.turret:add({name = 'Boom', position = m.vec3(0, 3, 0)})
    self.trolley = self.boom:add({name = 'Trolley'})
    self.hook = self.trolley:add({name = 'Hook'})
    self.lamp = self.boom:add({name = 'Lamp', position = m.vec3(3.4, -0.15, 0)})
    self.crate = self.tree:add({name = 'Crate'})

    self.meshes:add(self.crane, block, ink, m.compose({0, 0.15, 0}, nil, {1.2, 0.3, 1.2}))
    self.meshes:add(self.turret, rod, yellow, m.compose({0, 1.5, 0}, nil, {0.28, 3, 0.28}))
    self.meshes:add(self.turret, block, cream, m.compose({0, 3.3, 0}, nil, {0.5, 0.4, 0.5}))
    self.meshes:add(self.boom, block, yellow, m.compose({1.2, 0.1, 0}, nil, {4.8, 0.18, 0.22}))
    self.meshes:add(self.boom, block, ink, m.compose({-1.1, 0.05, 0}, nil, {0.5, 0.5, 0.5}))
    self.meshes:add(self.trolley, block, ink, m.compose({0, -0.05, 0}, nil, {0.3, 0.12, 0.3}))
    self.meshes:add(self.hook, block, ink, m.compose({0, 0.05, 0}, nil, {0.18, 0.1, 0.36}))
    self.meshes:add(self.hook, ball, parts.material('coral'), m.compose({0, -0.05, 0.12}, nil, {0.05, 0.05, 0.05}))
    self.meshes:add(self.lamp, rod, ink, m.compose({0, 0, 0.08}, m.fromAxisAngle(m.vec3(1, 0, 0), math.pi / 2), {0.12, 0.16, 0.12}))
    self.meshes:add(self.crate, block, wood, m.compose({0, 0, 0}, nil, {Parents.crateSize, Parents.crateSize, Parents.crateSize}))
    self.meshes:add(self.crate, block, cream, m.compose({0, 0, Parents.crateSize / 2}, nil, {0.3, 0.08, 0.01}))
end

-- Sets the local transforms and the inheritance from the values of the controls.
function Parents:apply()
    self.crane.scale = m.vec3(self.size, self.size, self.size)
    self.turret.rotation = m.fromAxisAngle(m.up(), math.rad(self.turn))
    self.trolley.x = self.run
    self.hook.y = -self.rope
    self.hook.inheritRotation = not self.ownTurn
    self.hook.inheritScale = not self.ownTurn
end

function Parents:change(key, value)
    self[key] = value
    self:apply()
    self:setCode(self:source())
end

function Parents:carry()
    if self.crate.parent then
        self:release()
        return
    end
    self:pick()
end

-- The hook takes the crate only when it hangs just over it.
function Parents:pick()
    local hook, crate = self.hook.worldPosition, self.crate.worldPosition
    local reach = Parents.reach + Parents.crateSize / 2
    if (hook - crate):length() > reach then
        self:log(string.format('The hook hangs %.2f m from the crate. Lower it onto the crate first.', (hook - crate):length()))
        return
    end
    local before = self.crate.worldPosition
    self.crate:setParent(self.hook, {keepWorld = self.keepWorld})
    if self.keepWorld then
        local gap = (self.crate.worldPosition - before):length()
        self.results:set('keepWorld', gap < 1.0e-4 and 'pass' or 'fail', 'A node keeps its place in the world under its new parent', string.format('The crate moved %.4f m in the world as it went under the hook, and now sits at %s in the space of the hook.', gap, Parents.vector(self.crate.position)))
    end
end

-- The crate leaves the hook where it is in the world and falls to the ground through a tween of its world position.
function Parents:release()
    self.crate:setParent(nil, {keepWorld = true})
    local place = self.crate.worldPosition
    local ground = m.vec3(place.x, Parents.crateSize / 2 * self.crate.worldScale.y, place.z)
    tween.to(self.crate, Parents.fallTime, {worldPosition = ground}, {ease = 'bounceOut', owner = self})
end

function Parents.vector(value)
    return string.format('(%.2f, %.2f, %.2f)', value.x, value.y, value.z)
end

-- The calls that place the parts, with the values of the controls.
function Parents:source()
    local lines = {
        "local turret = crane:add({name = 'Turret', position = m.vec3(0, 0.3, 0)})",
        string.format('turret.rotation = m.fromAxisAngle(m.up(), math.rad(%d))', self.turn),
        string.format('trolley.x, hook.y, crane.scale = %.2f, %.2f, m.vec3(%.2f, %.2f, %.2f)', self.run, -self.rope, self.size, self.size, self.size),
        string.format('hook.inheritRotation, hook.inheritScale = %s, %s', tostring(not self.ownTurn), tostring(not self.ownTurn)),
        string.format('crate:setParent(hook, {keepWorld = %s})', tostring(self.keepWorld)),
        'lamp:lookAt(crate.worldPosition, alongTheBoom)',
        "tween.to(crate, 0.7, {worldPosition = ground}, {ease = 'bounceOut'})",
    }
    return table.concat(lines, '\n')
end

function Parents:update(dt)
    Parents.super.update(self, dt)

    local target = self.crate.worldPosition
    local lamp = self.lamp.worldPosition
    -- The lamp always looks down at the crate, so the boom gives it an up that never lies along its view.
    self.lamp:lookAt(target, self.boom.worldRotation:rotate(m.vec3(1, 0, 0)))
    self.spot.position = lamp
    self.spot.direction = self.lamp.worldRotation:rotate(m.vec3(0, 0, -1))

    local top, bottom = self.trolley.worldPosition, self.hook.worldPosition
    self.rope3d.transform = parts.rod(top, bottom, 0.012)
    self.meshes:place()

    local where = self.crate.parent and string.format('a child of the hook at %s', Parents.vector(self.crate.position)) or 'on the ground'
    self:status(string.format('The hook hangs at %s in the world, %s in the space of the trolley. The crate is %s, at %s in the world. The tip of the boom is at %s.', Parents.vector(bottom), Parents.vector(self.trolley:toLocal(bottom)), where, Parents.vector(target), Parents.vector(self.boom:toWorld(m.vec3(3.6, 0, 0)))))
end

return Parents
