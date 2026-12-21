-- The physics of a glTF file added to a world: the file `physics-3d/playground.gltf` describes static colliders, crates and a bouncy ball with their materials, a pendulum on a joint and a trigger zone with the extensions `KHR_physics_rigid_bodies` and `KHR_implicit_shapes`, and the world makes their bodies, joint and sensor where the nodes stand. The person picks a node of the file and sees the body it made, its type and its mass, changes the friction and the bounce that its material gave it, grabs and throws the bodies, throws balls into the zone, which counts what it holds, and adds the file again. The code card shows the calls with the values on screen.
local gltf = require('haylen.gltf')
local haylen = require('haylen')
local m = require('haylen.math')
local physics3d = require('haylen.physics3d')
local scene = require('haylen.scene')
local ui = require('haylen.ui')

local PhysicsView3D = require('categories.physics-3d.physics-view')

local GltfPhysics = haylen.class('GltfPhysicsFile3D', PhysicsView3D)

GltfPhysics.file = 'physics-3d/playground.gltf'

-- The node that the person picks first, the highest crate over the ramp, the node of the pendulum and the node of the ground, by their places in the list of nodes, counted from one.
GltfPhysics.firstNode = 7
GltfPhysics.pendulumNode = 10
GltfPhysics.groundNode = 1

-- The time after which every run checks that the pendulum swung from its start at a sixth of a turn through the bottom of its swing.
GltfPhysics.checkTime = 1.5

function GltfPhysics:enter()
    self.document = gltf.read(GltfPhysics.file)
    self.picked = GltfPhysics.firstNode
    self.world = physics3d.world(scene.world(self))
    self.inside = 0
    -- Only the zone of the file that the world holds now counts, so a zone that was taken out with the file before counts nothing.
    self.world:on('sensorBegin', function(sensor)
        if sensor == self.zone then
            self.inside = self.inside + 1
        end
    end, {owner = self})
    self.world:on('sensorEnd', function(sensor)
        if sensor == self.zone then
            self.inside = self.inside - 1
        end
    end, {owner = self})
    self:reach(self.world)
    self:addFile()
    -- The file is the subject, so the camera frames every body of the file where its node stands.
    self:look({yaw = math.rad(-12), pitch = math.rad(24), bounds = self:extent()})
    self:label({text = 'Pendulum on the joint of the file', at = self.pendulum.position, size = 0.3})
    self:label({text = 'Trigger zone', at = self.zone.position, size = 0.6})

    -- The stepper lists every node of the file that made a body, by its name in the file.
    local items = {}
    for place, node in ipairs(self.document.nodes) do
        if self.physics:body(node) then
            items[#items + 1] = {id = tostring(place), text = node.name}
        end
    end
    local body = self:pickedBody()
    self:frame({
        code = self:codeText(),
        hint = 'The crates slide down the ramp, the ball bounces by the material of the file, the pendulum swings on the joint of the file and the zone counts the bodies inside it. The body of the node you pick draws green. Press a body and drag it, or hold the action button with the cross on it, to grab and throw it.',
        controls = {
            ui.formField{label = 'Node', ui.stepper{id = 'node', items = items, selected = tostring(self.picked), wrap = true, onChange = function(event) self:pick(tonumber(event.value)) end}},
            ui.formField{label = 'Friction', ui.slider{id = 'friction', value = body.friction, min = 0, max = 1, step = 0.05, showValue = true, decimals = 2, onChange = function(event) self:pickedBody().friction = event.value end}},
            ui.formField{label = 'Bounce', ui.slider{id = 'restitution', value = body.restitution, min = 0, max = 1, step = 0.05, showValue = true, decimals = 2, onChange = function(event) self:pickedBody().restitution = event.value end}},
            ui.button{id = 'again', text = 'Add the file again', onClick = function() self:addFile() end},
        },
    })
end

-- Takes the physics of the file out of the world, if the world holds it, and adds it again where the nodes stand.
function GltfPhysics:addFile()
    if self.physics then
        for _, entry in ipairs(self.physics.bodies) do
            self:forget(entry.body)
        end
        self.physics:destroy()
    end
    self.inside = 0
    self.physics = self.world:addGltf(self.document)
    self.pendulum = self.physics:body(self.document.nodes[GltfPhysics.pendulumNode])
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
    if self.gui then
        self:pick(self.picked)
    end
end

-- The body that the file made for the node the person picked.
function GltfPhysics:pickedBody()
    return self.physics:body(self.document.nodes[self.picked])
end

-- Picks a node and shows the friction and the bounce of its body on the sliders.
function GltfPhysics:pick(place)
    self.picked = place
    local body = self:pickedBody()
    self:set('friction', {value = body.friction})
    self:set('restitution', {value = body.restitution})
end

-- The picked body draws green, the ground of the file draws as the ground of the stage, the zone draws as water until a body enters it, and what does not move draws darker than what moves.
function GltfPhysics:paint(body)
    if body == self:pickedBody() then
        return 'good'
    end
    if body == self.physics:body(self.document.nodes[GltfPhysics.groundNode]) then
        return 'ground'
    end
    if body.sensor then
        return self.inside > 0 and 'accent' or 'water'
    end
    return body.type == 'static' and 'scenery' or 'body'
end

function GltfPhysics:fixedUpdate(step)
    self.world:step(step)
    self.time = self.time + step
    local down = self.pendulum.rotation:rotate(m.vec3(0, -1, 0))
    local angle = math.deg(math.atan(down.x, -down.y))
    self.lowestAngle = math.min(self.lowestAngle, angle)
    self.highestAngle = math.max(self.highestAngle, angle)
end

-- What the body of the picked node is, in the words of the card.
function GltfPhysics:describe(body)
    if body.sensor then
        return 'a sensor'
    end
    if body.type == 'dynamic' then
        return string.format('a dynamic body of %.0f kg', body.mass)
    end
    return string.format('a %s body', body.type)
end

-- The card shows how the file reaches the world and the body of the picked node with its friction and bounce on screen.
function GltfPhysics:codeText()
    local body = self:pickedBody()
    local node = self.document.nodes[self.picked]
    return table.concat({
        string.format("local document = gltf.read('%s')", GltfPhysics.file),
        'local physics = world:addGltf(document)',
        string.format('local body = physics:body(document.nodes[%d])  -- The node "%s" made %s.', self.picked, node.name, self:describe(body)),
        string.format('body.friction, body.restitution = %.2f, %.2f', body.friction, body.restitution),
        "world:on('sensorBegin', function(sensor, visitor) inside = inside + 1 end)",
    }, '\n')
end

function GltfPhysics:update(dt)
    GltfPhysics.super.update(self, dt)
    self:setCode(self:codeText())
    self:status(string.format('Bodies %d, joints %d, bodies in the zone %d.', #self.physics.bodies, #self.physics.joints, self.inside))
    if self.time >= GltfPhysics.checkTime and not self.checked then
        self.checked = true
        local swing = self.highestAngle - self.lowestAngle
        self:check('swing', swing > 90, 'The pendulum swings on the joint of the file', string.format('It swung from %.0f to %.0f degrees.', self.lowestAngle, self.highestAngle))
    end
end

return GltfPhysics
