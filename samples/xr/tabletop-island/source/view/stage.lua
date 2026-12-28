-- What the island stands on: the wooden base with its brass arch, the bowl of seeds, the table and the terrace, which leave the view in the room of the person.
local assets = require('haylen.assets')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')

local config = require('config')

local Stage = haylen.class('Stage')

-- Where the bowl stands on the table, in front of the block to its right.
Stage.bowl = m.vec3(0.36, config.stand.table, 0.37)

function Stage:init(world)
    self.world = world
    self.wood = graphics3d.newMaterial({roughness = 0.55})
    self.paint = graphics3d.newMaterial({shader = assets.shader('shaders/plant.shader')})
    self.paint:set('plant_feel', {0.8, 0, 0, 0})
    self.base = self:add('base', self.wood)
    self.bowl = self:add('bowl', self.wood, m.compose(Stage.bowl))
    self.surroundings = {self:add('table', self.wood), self:add('terrace', self.paint)}
end

function Stage:add(name, material, transform)
    return self.world:add({mesh = assets.load('models/' .. name .. '.glb').meshes[1], materials = {material}, transform = transform})
end

-- Shows the table and the terrace, or leaves the island alone on its base.
function Stage:setSurroundings(shown)
    for _, instance in ipairs(self.surroundings) do
        instance.visible = shown
    end
end

-- Lights the lanterns of the terrace by how dark it is.
function Stage:update(darkness)
    self.paint:set('plant_glow', {1, 0.72, 0.34, 0.25 + 3.2 * darkness})
end

return Stage
