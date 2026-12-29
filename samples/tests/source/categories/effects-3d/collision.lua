-- Collision: a shower of glowing particles over the plinth that hits what the person picks, a flat floor, the walls of a box, the heights of dunes, the distance field of three toys, the bodies of the same toys in a physics world or the depth of the view that shows them, and then bounces, sticks or dies there. The code card shows the emitter with its values.
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local particles3d = require('haylen.particles3d')
local physics3d = require('haylen.physics3d')
local procedural3d = require('haylen.procedural3d')
local ui = require('haylen.ui')

local Stage3D = require('harness.stage3d')
local glow = require('categories.effects-3d.glow')

local Collision = haylen.class('Collision', Stage3D)

Collision.yaw = math.rad(-25)
Collision.pitch = math.rad(24)
Collision.room = m.box3d({-2, 0, -1.4}, {2, 2.4, 1.4})

-- The height that the particles fall from and half the size of the area they fall over.
Collision.height = 2.2
Collision.pour = m.vec3(1.7, 0, 1.1)

-- What the particles hit, and for each one the part of the scene that shows it and the line of the card that hands it to the emitter.
Collision.kinds = {
    {id = 'floor', text = 'Floor'},
    {id = 'bounds', text = 'Walls of a box'},
    {id = 'heights', text = 'Heights'},
    {id = 'field', text = 'Distance field'},
    {id = 'world', text = 'Physics bodies'},
    {id = 'depth', text = 'Depth of the view'},
}
Collision.scenes = {
    floor = {},
    bounds = {shows = 'walls'},
    heights = {shows = 'dunes', gives = 'shower:setCollisionHeights(particles3d.newHeightField(heights, 65, {scale = scale, offset = offset}))'},
    field = {shows = 'toys', gives = 'shower:setCollisionField(toys)'},
    world = {shows = 'toys', gives = 'shower:setCollisionWorld(physics3d.world(scene.world(self)))'},
    depth = {shows = 'toys'},
}
Collision.outcomes = {{id = 'bounce', text = 'Bounce'}, {id = 'stick', text = 'Stick'}, {id = 'die', text = 'Die'}}

-- The samples along each side of the heights and the first and the last place that they cover.
Collision.samples = 65
Collision.low = m.vec3(-4, 0, -3)
Collision.high = m.vec3(4, 0, 3)

-- The toys, each with the edit of the distance field, the mesh and the shape of its body, all of one size.
Collision.toys = {
    {material = 'body', at = m.vec3(-1.05, 0.5, 0.2), edit = {shape = 'sphere', radius = 0.5}, mesh = function() return graphics3d.primitives.sphere({radius = 0.5, widthSegments = 64, heightSegments = 32}) end, body = function() return physics3d.newSphere(0.5) end},
    {material = 'soft', at = m.vec3(0.3, 0.4, -0.5), turn = m.fromAxisAngle({0, 1, 0}, 0.5), edit = {shape = 'box', size = m.vec3(0.8, 0.8, 0.8)}, mesh = function() return graphics3d.primitives.box({size = m.vec3(0.8, 0.8, 0.8)}) end, body = function() return physics3d.newBox({0.8, 0.8, 0.8}) end},
    {material = 'good', at = m.vec3(0.95, 0.3, 0.6), turn = m.fromAxisAngle({0, 0, 1}, math.pi / 2), edit = {shape = 'capsule', radius = 0.3, height = 1.4}, mesh = function() return graphics3d.primitives.capsule({radius = 0.3, height = 1.4, radialSegments = 48, capSegments = 16}) end, body = function() return physics3d.newCapsule(1.4, 0.3) end},
}

Collision.code = [[
local shower = particles3d.newEmitter({rate = 400, lifetime = {2, 3}, gravity = {0, -9.81, 0},
    collision = {type = 'field', result = 'bounce', bounce = 0.4, friction = 0.1}})
shower:setCollisionField(toys)]]

function Collision:enter()
    self:look({bounds = Collision.room, yaw = Collision.yaw, pitch = Collision.pitch})
    self:ground()
    self.support = particles3d.support()
    self.kind = Collision.kinds[4]
    self.hit = {result = 'bounce', bounce = 0.4, friction = 0.1}
    self.parts = {walls = {self:makeWalls()}, dunes = {self:makeDunes()}, toys = self:makeToys()}
    self:makeShower()
    self:frame({
        hint = 'The floor, the walls and the heights cost a few numbers for each particle, the distance field fits any still solid, the physics world gives every body to a few thousand particles, and the depth of the view needs no setup but sees only what the camera shows.' .. self:describeDepth(),
        controls = {
            ui.formField{label = 'Particles hit', ui.stepper{id = 'kind', items = Collision.kinds, selected = self.kind.id, wrap = true, onChange = function(event) self:pick(event.selected) end}},
            ui.formField{label = 'And then', ui.stepper{id = 'result', items = Collision.outcomes, selected = 'bounce', wrap = true, onChange = function(event) self:change('result', event.selected) end}},
            ui.formField{label = 'Speed that a bounce keeps', ui.slider{id = 'bounce', min = 0, max = 0.9, step = 0.05, value = 0.4, showValue = true, onChange = function(event) self:change('bounce', event.value) end}},
            ui.formField{label = 'Friction', ui.slider{id = 'friction', min = 0, max = 1, step = 0.05, value = 0.1, showValue = true, onChange = function(event) self:change('friction', event.value) end}},
        },
    })
    self:apply()
end

-- The end of the hint on a device whose particles do not see the depth of the view.
function Collision:describeDepth()
    if self.support.state == 'supported' then
        return ''
    end
    return ' On this device the particles fall through the depth of the view: ' .. self.support.reason
end

-- The edges of the box, which stands on the plinth under the emitter.
function Collision:makeWalls()
    local size = Collision.room.max - Collision.room.min
    local points = graphics3d.primitives.lineBox({size = size})
    return self:renderWorld():addLines({points = points, segments = true, width = 2, color = m.color('#CCFFFFFF'), transform = m.compose(Collision.room:center())})
end

-- The height of the dunes at a place, which run out to the plinth at the edges of their hill.
function Collision.dune(x, z)
    local hill = math.max(1 - (x / 2) ^ 2, 0) * math.max(1 - (z / 1.4) ^ 2, 0)
    return hill * (0.55 + 0.3 * math.sin(x * 3.2) * math.cos(z * 2.6))
end

-- The mesh of the dunes, and the heights of the same hill for the particles.
function Collision:makeDunes()
    local size = Collision.room.max - Collision.room.min
    local data = graphics3d.primitives.parametric(function(uvs, positions)
        for point = 0, #uvs // 2 - 1 do
            local x = (uvs[point * 2 + 1] - 0.5) * size.x
            local z = (0.5 - uvs[point * 2 + 2]) * size.z
            positions[point * 3 + 1] = x
            positions[point * 3 + 2] = Collision.dune(x, z)
            positions[point * 3 + 3] = z
        end
    end, {columns = 64, rows = 48})
    local heights = {}
    local step = (Collision.high - Collision.low) * (1 / (Collision.samples - 1))
    for row = 0, Collision.samples - 1 do
        for column = 0, Collision.samples - 1 do
            heights[#heights + 1] = Collision.dune(Collision.low.x + column * step.x, Collision.low.z + row * step.z)
        end
    end
    self.heights = particles3d.newHeightField(heights, Collision.samples, {scale = {step.x, 1, step.z}, offset = Collision.low})
    return self:renderWorld():add({mesh = graphics3d.newMesh(data), materials = {self:material('stone')}})
end

-- The meshes of the toys, with the distance field and the physics world that hold the same solids and the top of the plinth.
function Collision:makeToys()
    local bodies = physics3d.world(self:nodesWorld())
    bodies:addBody({type = 'static', shape = physics3d.newBox({12, 0.5, 12}), position = {0, -0.25, 0}})
    local edits = {{shape = 'plane'}}
    local meshes = {}
    for index, toy in ipairs(Collision.toys) do
        local turn = toy.turn or m.quat()
        meshes[index] = self:renderWorld():add({mesh = graphics3d.newMesh(toy.mesh()), materials = {self:material(toy.material)}, transform = m.compose(toy.at, turn)})
        bodies:addBody({type = 'static', shape = toy.body(), position = toy.at, rotation = turn})
        toy.edit.center = toy.at
        toy.edit.rotation = toy.turn
        edits[index + 1] = toy.edit
    end
    self.bodies = bodies
    self.field = procedural3d.newDistanceField({width = 118, height = 36, depth = 98, spacing = 0.06, origin = {-3.51, -0.42, -2.91}, band = 0.4, edits = edits})
    return meshes
end

-- Makes the emitter over the plinth and hands it everything that its particles may hit, of which the type of its collision takes one.
function Collision:makeShower()
    self.shower = particles3d.newEmitter({
        seed = 21, maxParticles = 1600, rate = 400, lifetime = {2, 3}, shape = 'box', shapeSize = Collision.pour, direction = {0, -1, 0}, speed = {0, 1}, spread = 0.3, gravity = {0, -9.81, 0},
        startSize = 0.07, endSize = 0.03, texture = glow.dot(), blend = 'additive', colors = {glow.brighten(m.color(1, 0.85, 0.45), 5), glow.brighten(m.color(1, 0.4, 0.2), 5)},
    })
    self.shower.position = m.vec3(0, Collision.height, 0)
    self.shower:setCollisionHeights(self.heights)
    self.shower:setCollisionField(self.field)
    self.shower:setCollisionWorld(self.bodies)
    self:renderWorld():add(self.shower)
end

function Collision:pick(id)
    for _, kind in ipairs(Collision.kinds) do
        if kind.id == id then
            self.kind = kind
        end
    end
    self:apply()
end

function Collision:change(key, value)
    self.hit[key] = value
    self:apply()
end

-- Shows what the particles hit, gives the emitter its collision and writes the card. The particles that hit the depth of the view live on the GPU.
function Collision:apply()
    for name, instances in pairs(self.parts) do
        for _, instance in ipairs(instances) do
            instance.visible = name == Collision.scenes[self.kind.id].shows
        end
    end

    local kind = self.kind.id
    local hit = self.hit
    local walls = m.box3d(Collision.room.min - self.shower.position, Collision.room.max - self.shower.position)
    self.shower:configure({simulation = kind == 'depth' and 'gpu' or 'cpu', collision = {type = kind, y = -Collision.height, area = walls, result = hit.result, bounce = hit.bounce, friction = hit.friction}})

    local places = {floor = ' y = -2.2,', bounds = ' area = walls,'}
    local lines = {
        string.format("local shower = particles3d.newEmitter({%srate = 400, lifetime = {2, 3},", kind == 'depth' and "simulation = 'gpu', " or ''),
        "    gravity = {0, -9.81, 0}, collision = {",
        string.format("        type = '%s',%s result = '%s', bounce = %.2f, friction = %.2f}})", kind, places[kind] or '', hit.result, hit.bounce, hit.friction),
    }
    lines[#lines + 1] = Collision.scenes[kind].gives
    lines[#lines + 1] = 'shower:update(dt)'
    self:setCode(table.concat(lines, '\n'))
end

function Collision:update(dt)
    Collision.super.update(self, dt)
    self.shower:update(dt)
    self:status(string.format('Particles %d on the %s, %s, %s', self.shower.count, self.shower.simulation == 'gpu' and 'GPU' or 'CPU', self.kind.text:lower(), self.hit.result))
end

return Collision
