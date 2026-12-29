-- The particles of the cove: one emitter for each kind, which moves to where something happens and lets a few particles go.
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local particles3d = require('haylen.particles3d')

local Textures = require('world.textures')

local Effects = haylen.class('Effects')

-- What each kind looks like. The kinds that glow add their light to what lies behind them, and the others take the light of the day.
Effects.kinds = {
    dust = {maxParticles = 60, shape = 'hemisphere', shapeSize = {0.16, 0, 0}, directionMode = 'outward', spread = 0, lifetime = {0.4, 0.7}, speed = {0.3, 0.8}, damping = 2, gravity = m.vec3(0, 1.4, 0), startSize = {0.12, 0.2}, endSize = {0.35, 0.5}, colors = {'#B4F0DCA8', '#00F0DCA8'}},
    sand = {maxParticles = 160, shape = 'hemisphere', shapeSize = {0.45, 0, 0}, directionMode = 'outward', spread = 0, lifetime = {0.5, 0.9}, speed = {1.2, 3}, gravity = m.vec3(0, -7, 0), startSize = {0.1, 0.24}, endSize = {0.05, 0.1}, colors = {'#FFF0D08A', '#00F0D08A'}},
    puff = {maxParticles = 80, shape = 'sphere', shapeSize = {0.4, 0, 0}, directionMode = 'outward', spread = 0, lifetime = {0.5, 0.9}, speed = {0.4, 1.2}, damping = 2, gravity = m.vec3(0, 0.8, 0), startSize = {0.3, 0.5}, endSize = {0.7, 1}, colors = {'#DCFFFFFF', '#00FFFFFF'}},
    splash = {maxParticles = 200, shape = 'cone', shapeSize = {0.35, 0, 0}, spread = 1.4, lifetime = {0.5, 0.9}, speed = {2, 4.2}, gravity = m.vec3(0, -9.81, 0), startSize = {0.12, 0.26}, endSize = {0.06, 0.12}, colors = {'#F0E8FBFF', '#00E8FBFF'}},
    wake = {maxParticles = 240, shape = 'box', shapeSize = {0.55, 0.025, 0.25}, spread = 0, lifetime = {0.9, 1.6}, speed = {0.1, 0.5}, startSize = {0.25, 0.4}, endSize = {0.8, 1.1}, colors = {'#B0F2FDFF', '#00F2FDFF'}},
    sparks = {glow = 5, maxParticles = 220, shape = 'sphere', shapeSize = {0.15, 0, 0}, directionMode = 'outward', spread = 0, lifetime = {0.25, 0.6}, speed = {2.5, 6}, gravity = m.vec3(0, -6, 0), startSize = {0.08, 0.15}, endSize = 0.02, colors = {'#FFFFE08A', '#00FF8A2A'}},
    flames = {glow = 3.2, maxParticles = 420, shape = 'cone', shapeSize = {0.55, 0, 0}, spread = 0.24, lifetime = {0.45, 0.9}, speed = {1.6, 2.9}, startSize = {0.55, 0.85}, endSize = {0.08, 0.16}, colors = {'#FFFFC04A', '#00FF3E12'}},
    smoke = {maxParticles = 160, shape = 'sphere', shapeSize = {0.35, 0, 0}, directionMode = 'outward', spread = 0, lifetime = {2, 3.2}, speed = {0.2, 0.5}, gravity = m.vec3(0.35, 0.9, 0.1), damping = 0.6, startSize = {0.5, 0.7}, endSize = {1.5, 2.1}, colors = {'#6A5A5670', '#005A5670'}},
    fireflies = {glow = 4, maxParticles = 60, shape = 'box', shapeSize = {13, 1, 13}, spread = 0, lifetime = {2.5, 4.5}, speed = {0.1, 0.35}, startSize = 0.07, endSize = 0.05, colors = {'#FFD8FF7A', '#00D8FF7A'}},
}

-- The particles that leave a beacon in each second, and those that leave the boat for each meter that it goes.
Effects.flameRate = 46
Effects.smokeRate = 5
Effects.wakeRate = 5
Effects.fireflyRate = 9

function Effects:init(world)
    self.emitters = {}
    self.owed = {}
    local puff = Textures.puff(0.35)
    local glow = Textures.puff(1)
    for name, kind in pairs(Effects.kinds) do
        local material = graphics3d.newMaterial({model = 'unlit', shader = graphics3d.surfaceShader('particle'), alphaMode = 'blend', blend = kind.glow and 'additive' or 'normal'})
        local options = {rate = 0, seed = 17, materials = {material}}
        for key, value in pairs(kind) do
            if key ~= 'glow' then
                options[key] = value
            end
        end
        material:set('particle_texture', kind.glow and glow or puff)
        material:set('particle_color', {kind.glow or 1, kind.glow or 1, kind.glow or 1, 1})
        local emitter = particles3d.newEmitter(options)
        world:add(emitter)
        self.emitters[name] = {emitter = emitter, material = material, glow = kind.glow}
    end
end

-- Lets `count` particles of a kind go from a point.
function Effects:emit(name, position, count)
    local emitter = self.emitters[name].emitter
    emitter.position = position
    emitter:burst(count)
end

-- Lets the particles go that a steady stream owes after the share `amount` of a particle, and keeps the rest for later under the key of the stream.
function Effects:pour(name, key, position, amount)
    local owed = (self.owed[key] or 0) + amount
    local count = math.floor(owed)
    self.owed[key] = owed - count
    if count > 0 then
        self:emit(name, position, count)
    end
end

-- A puff starts over the ground and rises as fast as it grows, so the ground cuts through none.
function Effects:dust(position)
    self:emit('dust', position + m.vec3(0, 0.13, 0), 3)
end

function Effects:sand(position)
    self:emit('sand', position + m.vec3(0, 0.05, 0), 26)
end

function Effects:puff(position)
    self:emit('puff', position, 12)
end

function Effects:splash(position)
    self:emit('splash', position, 26)
end

function Effects:hit(position)
    self:emit('sparks', position, 18)
end

function Effects:ignite(position)
    self:emit('sparks', position, 70)
    self:emit('flames', position, 60)
end

-- The fire of a beacon, whose streams keep their count by the place of the beacon.
function Effects:burn(position, dt)
    self:pour('flames', 'flames' .. position.x, position, Effects.flameRate * dt)
    self:pour('smoke', 'smoke' .. position.x, position + m.vec3(0, 1.5, 0), Effects.smokeRate * dt)
end

function Effects:wake(position, speed, dt)
    self:pour('wake', 'wake', position, Effects.wakeRate * speed * dt)
end

function Effects:fireflies(position, dt)
    self:pour('fireflies', 'fireflies', position + m.vec3(0, 1.4, 0), Effects.fireflyRate * dt)
end

function Effects:clear()
    self.owed = {}
    for _, kind in pairs(self.emitters) do
        kind.emitter:clear()
    end
end

-- Moves the particles. The dust and the foam darken with the night, whose light is the share `daylight` of the day.
function Effects:update(dt, daylight)
    for _, kind in pairs(self.emitters) do
        kind.emitter:update(dt)
        if not kind.glow then
            kind.material:set('particle_color', {daylight, daylight, daylight * 1.05, 1})
        end
    end
end

return Effects
