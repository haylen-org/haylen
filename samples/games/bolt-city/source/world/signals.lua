-- The traffic lights. Every crossing of the city shows the same moment: first the streets along `x` go, then those along `z`, with a moment in which nobody goes between them.
local assets = require('haylen.assets')
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')

local config = require('config')

local Signals = haylen.class('Signals')

-- The lights with the names of their materials in the model.
Signals.lights = {{name = 'go', material = 'green', color = '#3BE07A'}, {name = 'slow', material = 'amber', color = '#FFB636'}, {name = 'stop', material = 'red', color = '#FF4A3D'}}

function Signals:init(districts)
    self.districts = districts
    self.time = 0
    local model = assets.load('models/props/signal.glb')
    self.mesh = model.meshes[1]
    self.looks = {}
    for _, light in ipairs(Signals.lights) do
        local materials = model:meshMaterials(1)
        materials[model:findMaterialSlot(1, light.material)] = graphics3d.newMaterial({baseColor = light.color, roughness = 0.4, emissiveColor = light.color, emissiveStrength = 5})
        self.looks[light.name] = materials
    end
    self.states = {x = 'go', z = 'stop'}
    districts:on('loaded', function(_, parts) self:show(parts) end)
    for _, parts in pairs(districts.parts) do
        self:show(parts)
    end
end

function Signals:show(parts)
    for axis, state in pairs(self.states) do
        for _, node in ipairs(parts.signals[axis]) do
            graphics3d.setMesh(node:find('Signal'):component('mesh3d'), self.mesh, self.looks[state])
        end
    end
end

-- What the streets along an axis show, after the seconds of the round that went by for them.
function Signals.stateAt(seconds)
    local times = config.signals
    if seconds < times.go then
        return 'go'
    end
    return seconds < times.go + times.slow and 'slow' or 'stop'
end

function Signals:update(dt)
    local times = config.signals
    local half = times.go + times.slow + times.clear
    self.time = (self.time + dt) % (half * 2)
    local x, z = Signals.stateAt(self.time), Signals.stateAt((self.time + half) % (half * 2))
    if x ~= self.states.x or z ~= self.states.z then
        self.states.x, self.states.z = x, z
        for _, parts in pairs(self.districts.parts) do
            self:show(parts)
        end
    end
end

-- Whether a car on a street along `axis` may enter the crossing.
function Signals:isOpen(axis)
    return self.states[axis] == 'go'
end

return Signals
