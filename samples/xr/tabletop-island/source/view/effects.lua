-- The small particles of the island: earth under a hand, splashes, puffs of what lands or moves in, the spout of the whale, the smoke of the chimneys and the fireflies of the night.
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local particles3d = require('haylen.particles3d')

local Glow = require('view.glow')

local Effects = haylen.class('Effects')

-- What each kind looks like, at the size of the table. The kinds that glow add their light to what lies behind them.
Effects.kinds = {
    earth = {maxParticles = 120, shape = 'hemisphere', shapeSize = {0.03, 0, 0}, directionMode = 'outward', spread = 0.3, lifetime = {0.35, 0.6}, speed = {0.04, 0.10}, gravity = m.vec3(0, -0.35, 0), startSize = {0.003, 0.006}, endSize = {0.001, 0.002}, colors = {'#FFB07A4C', '#00B07A4C'}},
    splash = {maxParticles = 120, shape = 'cone', shapeSize = {0.006, 0, 0}, spread = 1.2, lifetime = {0.3, 0.55}, speed = {0.08, 0.17}, gravity = m.vec3(0, -0.6, 0), startSize = {0.003, 0.006}, endSize = {0.001, 0.003}, colors = {'#F0F2FDFF', '#00F2FDFF'}},
    spout = {maxParticles = 90, shape = 'cone', shapeSize = {0.002, 0, 0}, spread = 0.35, lifetime = {0.4, 0.7}, speed = {0.15, 0.24}, gravity = m.vec3(0, -0.5, 0), startSize = {0.003, 0.006}, endSize = {0.004, 0.008}, colors = {'#F0F2FDFF', '#00F2FDFF'}},
    puff = {maxParticles = 90, shape = 'hemisphere', shapeSize = {0.012, 0, 0}, directionMode = 'outward', spread = 0, lifetime = {0.4, 0.75}, speed = {0.02, 0.06}, damping = 2, startSize = {0.008, 0.014}, endSize = {0.016, 0.026}, colors = {'#D0FFFFFF', '#00FFFFFF'}},
    smoke = {maxParticles = 60, shape = 'sphere', shapeSize = {0.001, 0, 0}, directionMode = 'outward', spread = 0, lifetime = {2, 3}, speed = {0.002, 0.005}, gravity = m.vec3(0.004, 0.012, 0), startSize = {0.004, 0.006}, endSize = {0.014, 0.02}, colors = {'#00F4F0F6', '#A0F4F0F6', '#00F4F0F6'}},
    fireflies = {glow = 5, maxParticles = 40, shape = 'box', shapeSize = {0.02, 0.012, 0.02}, spread = 3.1, lifetime = {2, 4}, speed = {0.004, 0.012}, startSize = 0.0035, endSize = 0.0025, colors = {'#00D8FF7A', '#FFD8FF7A', '#40D8FF7A', '#FFD8FF7A', '#00D8FF7A'}},
}

function Effects:init(world)
    self.owed = {}
    self.emitters = {}
    local texture, glow = Glow.texture(1, 0.4), Glow.texture(1)
    for name, kind in pairs(Effects.kinds) do
        local material = graphics3d.newMaterial({model = 'unlit', shader = graphics3d.surfaceShader('particle'), alphaMode = 'blend', blend = kind.glow and 'additive' or 'normal'})
        material:set('particle_texture', kind.glow and glow or texture)
        material:set('particle_color', {kind.glow or 1, kind.glow or 1, kind.glow or 1, 1})
        local options = {rate = 0, seed = 17, materials = {material}}
        for key, value in pairs(kind) do
            if key ~= 'glow' then
                options[key] = value
            end
        end
        local emitter = particles3d.newEmitter(options)
        world:add(emitter)
        self.emitters[name] = {emitter = emitter, material = material, glow = kind.glow}
    end
end

-- Lets `count` particles of a kind go from a point.
function Effects:emit(name, at, count)
    local emitter = self.emitters[name].emitter
    emitter.position = m.vec3(at.x, at.y, at.z)
    emitter:burst(count)
end

-- Lets the particles go that a steady stream owes after the share `amount` of a particle, and keeps the rest for later under the key of the stream.
function Effects:pour(name, key, at, amount)
    local owed = (self.owed[key] or 0) + amount
    local count = math.floor(owed)
    self.owed[key] = owed - count
    if count > 0 then
        self:emit(name, at, count)
    end
end

-- Moves every particle and gives those that take no light of their own the light of the hour, a share of white.
function Effects:update(dt, light)
    for _, kind in pairs(self.emitters) do
        kind.emitter:update(dt)
        if not kind.glow then
            kind.material:set('particle_color', {light[1], light[2], light[3], 1})
        end
    end
end

return Effects
