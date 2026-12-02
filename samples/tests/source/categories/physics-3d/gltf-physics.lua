-- The physics of a glTF file added to a world: the file `physics-3d/playground.gltf` describes static colliders, crates and a bouncy ball with their materials, a pendulum on a joint and a trigger zone with the extensions `KHR_physics_rigid_bodies` and `KHR_implicit_shapes`, and the world makes their bodies, joint and sensor where the nodes stand.
local gltf = require('haylen.gltf')
local haylen = require('haylen')
local m = require('haylen.math')
local physics3d = require('haylen.physics3d')
local ui = require('haylen.ui')

local PhysicsView3D = require('categories.physics-3d.physics-view')

local GltfPhysics = haylen.class('GltfPhysicsFile3D', PhysicsView3D)

GltfPhysics.code = [[
local document = gltf.read('physics-3d/playground.gltf')
local physics = world:addGltf(document)
local zone = physics:body(document.nodes[13])
world:on('sensorBegin', function(sensor, visitor) print(visitor.data) end)]]

function GltfPhysics:enter()
    self:frame{
        code = GltfPhysics.code,
        hint = 'The crates slide down the ramp, the ball bounces by its material and the pendulum swings on its joint. The zone on the right counts the bodies inside it. Add the file again to drop everything once more.',
        controls = {
            ui.button{id = 'again', text = 'Add the file again', onClick = function() self:addFile() end},
        },
        focus = 'again',
    }
    self.document = gltf.read('physics-3d/playground.gltf')
    self.world = physics3d.newWorld({owner = self})
    self.inside = 0
    self.world:on('sensorBegin', function()
        self.inside = self.inside + 1
    end, {owner = self})
    self.world:on('sensorEnd', function()
        self.inside = self.inside - 1
    end, {owner = self})
    self:addFile()
    self:look({pitch = math.rad(20)})
end

-- The time after which every run checks that the pendulum swung from its start at a sixth of a turn through the bottom of its swing.
GltfPhysics.checkTime = 1.5

-- Takes the physics of the file out of the world, if the world holds it, and adds it again where the nodes stand.
function GltfPhysics:addFile()
    if self.physics then
        self.physics:destroy()
    end
    self:clear()
    self.inside = 0
    self.physics = self.world:addGltf(self.document)
    self.pendulum = self.physics:body(self.document.nodes[10])
    self.time = 0
    self.lowestAngle, self.highestAngle = math.huge, -math.huge
    self.checked = false
    self.zone = nil
    for _, entry in ipairs(self.physics.bodies) do
        if entry.body.sensor then
            self.zone = entry.body
        end
        self:show(entry.body, {color = function(body) return self:paint(body) end, castsShadows = not entry.body.sensor})
    end
end

-- The zone draws as water until a body enters it, and what does not move draws darker than what moves.
function GltfPhysics:paint(body)
    if body.sensor then
        return self.inside > 0 and 'hot' or 'water'
    end
    return body.type == 'static' and 'static' or 'body'
end

function GltfPhysics:fixedUpdate(step)
    self.world:step(step)
    self.time = self.time + step
    local down = self.pendulum.rotation:rotate(m.vec3(0, -1, 0))
    local angle = math.deg(math.atan(down.x, -down.y))
    self.lowestAngle = math.min(self.lowestAngle, angle)
    self.highestAngle = math.max(self.highestAngle, angle)
end

function GltfPhysics:update(dt)
    GltfPhysics.super.update(self, dt)
    local physics = self.physics
    self:status(string.format('The file made %d bodies and %d joints, and %d bodies are in the zone.', #physics.bodies, #physics.joints, self.inside))
    if self.time >= GltfPhysics.checkTime and not self.checked then
        self.checked = true
        local swing = self.highestAngle - self.lowestAngle
        self:check('swing', swing > 90, 'The pendulum swings on the joint of the file', string.format('It swung from %.0f to %.0f degrees.', self.lowestAngle, self.highestAngle))
    end
end


return GltfPhysics
