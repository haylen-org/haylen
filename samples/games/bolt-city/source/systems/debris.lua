-- What flies off when something breaks: the bolts, gears and springs of a robot and the planks of a crate, each a body of the physics that lies around for a while.
local assets = require('haylen.assets')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local physics3d = require('haylen.physics3d')

local Debris = haylen.class('Debris')

-- The parts of a robot with the share of the size of their models, whose gear and cell are made for the missions, so none is larger than the head of the mechanic. Each lies on the street for some seconds before it shrinks away.
Debris.parts = {{name = 'bolt', size = 0.8}, {name = 'gear', size = 0.34}, {name = 'spring', size = 0.9}, {name = 'cell', size = 0.4}}
Debris.life = 7
Debris.shrink = 0.5
Debris.most = 72

function Debris:init(world, physics)
    self.world = world
    self.physics = physics
    self.pieces = {}
    self.models = {}
    for index, part in ipairs(Debris.parts) do
        local model = assets.load('models/props/' .. part.name .. '.glb')
        self.models[index] = {mesh = model.meshes[1], materials = model.materials, size = part.size}
    end
    self.shape = physics3d.newBox({0.22, 0.12, 0.22}, {density = 500})
    self.wood = graphics3d.newMaterial({baseColor = '#C58A4A', roughness = 0.85})
    -- One hidden instance of each part lets the city prepare them before it shows, so the first robot that breaks shows its parts at once.
    for _, model in ipairs(self.models) do
        world:add({mesh = model.mesh, materials = model.materials, visible = false})
    end
    world:add({mesh = graphics3d.newMesh(graphics3d.primitives.box()), materials = {self.wood}, visible = false})
    self.fracture = physics:addFracture({maxPieces = 60, pieceLifetime = Debris.life + 1, seed = 5})
end

-- Throws the parts of a robot out from a point, to the side that looks away from the point `eye`, so none flies into the picture.
function Debris:scatter(place, count, speed, eye)
    local away = m.vec3(place.x - eye.x, 0, place.z - eye.z)
    local middle = math.atan(away.z, away.x)
    for index = 1, count do
        local model = self.models[(index - 1) % #self.models + 1]
        local angle = middle + (index - 0.5) / count * math.pi - math.pi / 2 + (math.random() - 0.5) * 0.3
        local out = m.vec3(math.cos(angle), 0.9 + math.random() * 0.8, math.sin(angle))
        local body = self.physics:addBody({
            shape = self.shape,
            position = place + m.vec3(math.cos(angle) * 0.3, 0.2 + math.random() * 0.5, math.sin(angle) * 0.3),
            linearVelocity = out * (speed * (0.6 + math.random() * 0.6)),
            angularVelocity = m.vec3(math.random() * 16 - 8, math.random() * 16 - 8, math.random() * 16 - 8),
            friction = 0.7,
            restitution = 0.35,
            category = 'bolts',
            mask = {'world', 'props', 'cars'},
        })
        self:follow(body, self.world:add({mesh = model.mesh, materials = model.materials}), true, model.size)
    end
end

-- Keeps showing a body with an instance until its time ends. The oldest one leaves when there are too many.
function Debris:follow(body, instance, owned, size)
    if #self.pieces >= Debris.most then
        self:drop(table.remove(self.pieces, 1))
    end
    self.pieces[#self.pieces + 1] = {body = body, instance = instance, age = 0, owned = owned, size = size or 1}
end

function Debris:drop(piece)
    self.world:remove(piece.instance)
    if piece.owned and piece.body.valid then
        piece.body:remove()
    end
end

-- Lets a wooden thing of the streets break into planks from a hit at a point.
function Debris:shatter(node, point)
    local body = physics3d.body(node:component('body3d'))
    self.fracture:addBody(body, {energy = 1e6, cuts = 3})
    for _, piece in ipairs(self.fracture:shatter(body, point)) do
        local mesh = graphics3d.newMesh({positions = piece.shape:triangles(), generateNormals = 0.5})
        piece.category = 'bolts'
        self:follow(piece, self.world:add({mesh = mesh, materials = {self.wood}}), false)
    end
    node:destroy()
end

function Debris:update(dt)
    for index = #self.pieces, 1, -1 do
        local piece = self.pieces[index]
        piece.age = piece.age + dt
        local left = Debris.life + Debris.shrink - piece.age
        if left <= 0 or not piece.body.valid then
            self:drop(piece)
            table.remove(self.pieces, index)
        else
            local position, rotation = piece.body:renderTransform()
            local size = piece.size * m.saturate(left / Debris.shrink)
            piece.instance.transform = m.compose(position, rotation, {size, size, size})
        end
    end
end

return Debris
