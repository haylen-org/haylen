-- Mesh shapes: glowing particles that leave the surface, the inside or the sharp edges of a mesh that the person picks, a gem that turns, a gear that turns or a character that walks, whose shape follows its pose in every frame. The mesh shows through its own glass, so the particles draw where they are born. The code card shows the emitter with its values.
local animation3d = require('haylen.animation3d')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local particles3d = require('haylen.particles3d')
local ui = require('haylen.ui')

local Buddy = require('categories.animation-3d.buddy')
local Stage3D = require('harness.stage3d')
local glow = require('categories.effects-3d.glow')

local MeshShapes = haylen.class('MeshShapes', Stage3D)

MeshShapes.yaw = math.rad(-25)
MeshShapes.pitch = math.rad(15)
MeshShapes.bounds = m.box3d({-1.1, 0, -0.9}, {1.1, 2.2, 0.9})

-- The height that the gem and the gear turn at and how fast, in radians per second.
MeshShapes.height = 1.1
MeshShapes.pace = 0.5

MeshShapes.meshes = {{id = 'gem', text = 'Gem'}, {id = 'gear', text = 'Gear'}, {id = 'character', text = 'Character'}}
MeshShapes.places = {{id = 'mesh', text = 'Surface'}, {id = 'meshVolume', text = 'Inside'}, {id = 'meshEdge', text = 'Edges'}}

-- The teeth of the gear with the radii of their feet and their tips.
MeshShapes.teeth = 10
MeshShapes.foot = 0.62
MeshShapes.tip = 0.85

MeshShapes.code = [[
local shape = particles3d.newMeshShape(graphics3d.primitives.icosphere({radius = 0.85}))
local glow = particles3d.newEmitter({shape = 'mesh', shapeMesh = shape,
    directionMode = 'outward', speed = {0.02, 0.12}, rate = 1500, lifetime = {0.6, 1.2}})]]

function MeshShapes:enter()
    self:look({bounds = MeshShapes.bounds, yaw = MeshShapes.yaw, pitch = MeshShapes.pitch})
    self:ground()
    self.time = 0
    self.mesh = 'gem'
    self.place = 'mesh'
    self.moving = true
    self.subjects = {gem = self:makeSolid(graphics3d.primitives.icosphere({radius = 0.85, subdivisions = 0})), gear = self:makeSolid(self:gearData()), character = self:makeCharacter()}
    self.glow = particles3d.newEmitter({
        seed = 9, maxParticles = 2400, rate = 1500, lifetime = {0.6, 1.2}, shape = 'mesh', shapeMesh = self.subjects.gem.shape, directionMode = 'outward', spread = 0.4, speed = {0.02, 0.12},
        startSize = 0.035, endSize = 0.012, texture = glow.dot(), blend = 'additive', colors = {glow.brighten(m.color(0.6, 0.9, 1), 5), glow.brighten(m.color(0.3, 0.5, 1, 0), 5)},
    })
    self:renderWorld():add(self.glow)
    self:frame({
        hint = 'The particles leave outward from even places on the surface, from anywhere inside the closed mesh, or from the edges where two faces meet at a sharp angle. They start on the mesh as it stands now, so they follow the turn of the gem and every step of the character.',
        controls = {
            ui.formField{label = 'Mesh', ui.stepper{id = 'mesh', items = MeshShapes.meshes, selected = self.mesh, wrap = true, onChange = function(event) self:pickMesh(event.selected) end}},
            ui.formField{label = 'Particles leave from the', ui.stepper{id = 'place', items = MeshShapes.places, selected = self.place, wrap = true, onChange = function(event) self:pickPlace(event.selected) end}},
            ui.toggle{id = 'moving', text = 'Mesh moves', checked = true, onChange = function(event) self.moving = event.checked end},
        },
    })
    self:apply()
end

-- The outline of the gear, whose teeth stand between flat gaps, raised along its axis around the origin.
function MeshShapes:gearData()
    local outline = {}
    for tooth = 0, MeshShapes.teeth - 1 do
        for step, radius in ipairs({MeshShapes.foot, MeshShapes.tip, MeshShapes.tip, MeshShapes.foot}) do
            local angle = (tooth + (step - 1) * 0.25) / MeshShapes.teeth * 2 * math.pi
            outline[#outline + 1] = m.vec2(math.cos(angle) * radius, math.sin(angle) * radius)
        end
    end
    return graphics3d.meshTools.merge({{mesh = graphics3d.primitives.extrude({outline}, {depth = 0.35}), transform = m.compose({0, 0, -0.175})}})
end

-- A mesh of the data with the shape that particles leave.
function MeshShapes:makeSolid(data)
    local instance = self:renderWorld():add({mesh = graphics3d.newMesh(data), materials = {self:material('glass')}, visible = false})
    return {instance = instance, shape = particles3d.newMeshShape(data), height = MeshShapes.height}
end

-- The character of the tests of animation, whose shape takes the weights of its skin.
function MeshShapes:makeCharacter()
    self.buddy = Buddy()
    self.pose = animation3d.newPose(self.buddy.skeleton)
    self.copy = self.buddy:newCopy()
    local data = graphics3d.newMeshData({positions = self.buddy.positions, normals = self.buddy.normals, indices = self.buddy.indices})
    local instance = self:renderWorld():add({mesh = self.copy.mesh, materials = {self:material('glass')}, visible = false})
    return {instance = instance, shape = particles3d.newMeshShape(data, {skinWeights = self.buddy.weights}), height = 0, skinned = true}
end

function MeshShapes:pickMesh(id)
    self.mesh = id
    self:apply()
end

function MeshShapes:pickPlace(id)
    self.place = id
    self:apply()
end

-- Whether the mesh has the place that the particles are to leave from.
function MeshShapes:hasPlace(shape)
    return self.place == 'mesh' or (self.place == 'meshVolume' and shape.hasVolume) or (self.place == 'meshEdge' and shape.hasEdges)
end

-- Shows the picked mesh alone, gives the emitter its shape and writes the card. A mesh without the picked place emits from its surface.
function MeshShapes:apply()
    local subject = self.subjects[self.mesh]
    for _, other in pairs(self.subjects) do
        other.instance.visible = other == subject
    end
    self.place = self:hasPlace(subject.shape) and self.place or 'mesh'
    self.gui:set('place', {selected = self.place})
    self.glow:configure({shape = self.place, shapeMesh = subject.shape})
    self.glow:clear()

    local lines = {
        subject.skinned and 'local shape = particles3d.newMeshShape(data, {skinWeights = weights})' or 'local shape = particles3d.newMeshShape(data)',
        string.format("local glow = particles3d.newEmitter({shape = '%s', shapeMesh = shape,", self.place),
        "    directionMode = 'outward', speed = {0.02, 0.12}, rate = 1500, lifetime = {0.6, 1.2}})",
        subject.skinned and 'shape:setPose(skin, pose)' or 'glow.rotation = turn',
        'glow:update(dt)',
    }
    self:setCode(table.concat(lines, '\n'))
end

-- Stands the mesh and the emitter where the time puts them: the solids turn, and the character walks on the spot.
function MeshShapes:standMesh()
    local subject = self.subjects[self.mesh]
    local turn = subject.skinned and m.quat() or m.fromAxisAngle({0, 1, 0}, self.time * MeshShapes.pace)
    local at = m.vec3(0, subject.height, 0)
    if subject.skinned then
        local walk = self.buddy.clips.walk
        self.pose:setRest()
        self.pose:sample(walk, self.time % walk.duration)
        self.pose:computeModelMatrices()
        self.buddy:bend(self.copy, self.pose, false)
        subject.shape:setPose(self.buddy.skin, self.pose)
    end
    subject.instance.transform = m.compose(at, turn)
    self.glow.position = at
    self.glow.rotation = turn
end

function MeshShapes:update(dt)
    MeshShapes.super.update(self, dt)
    if self.moving then
        self.time = self.time + dt
    end
    self:standMesh()
    self.glow:update(dt)
    self:status(string.format('Mesh %s, particles %d', self.mesh, self.glow.count))
end

return MeshShapes
