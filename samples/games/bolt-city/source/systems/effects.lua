-- The particles of the city: one emitter for each kind, which moves to where something happens and lets a few particles go.
local graphics3d = require('haylen.graphics3d')
local haylen = require('haylen')
local m = require('haylen.math')
local particles3d = require('haylen.particles3d')

local Textures = require('world.textures')

local Effects = haylen.class('Effects')

-- What each kind looks like. The kinds that glow add their light to what lies behind them, the wet ones give back the light of the sky and of the lamps, and the others take the light of the day. The big ones fade over the meters of `soft` where they meet the ground and the things in them, in the rich detail.
Effects.kinds = {
    dust = {soft = 0.15, maxParticles = 120, shape = 'hemisphere', shapeSize = {0.2, 0, 0}, directionMode = 'outward', spread = 0, lifetime = {0.4, 0.8}, speed = {0.3, 0.9}, damping = 2, gravity = m.vec3(0, 0.5, 0), startSize = {0.14, 0.26}, endSize = {0.45, 0.7}, colors = {'#A0E8E0D0', '#00E8E0D0'}},
    skid = {soft = 0.35, maxParticles = 200, shape = 'sphere', shapeSize = {0.15, 0, 0}, directionMode = 'outward', spread = 0, lifetime = {0.7, 1.3}, speed = {0.2, 0.7}, damping = 1, gravity = m.vec3(0, 0.7, 0), startSize = {0.3, 0.45}, endSize = {1.1, 1.6}, colors = {'#7CF2F4F8', '#00F2F4F8'}},
    splash = {maxParticles = 200, shape = 'cone', shapeSize = {0.35, 0, 0}, spread = 1.4, lifetime = {0.5, 0.9}, speed = {2, 4.2}, gravity = m.vec3(0, -9.81, 0), startSize = {0.12, 0.26}, endSize = {0.06, 0.12}, colors = {'#F0E8FBFF', '#00E8FBFF'}},
    sparks = {glow = 6, maxParticles = 420, shape = 'sphere', shapeSize = {0.08, 0, 0}, directionMode = 'outward', spread = 0, lifetime = {0.2, 0.55}, speed = {2.5, 7}, gravity = m.vec3(0, -9, 0), startSize = {0.05, 0.11}, endSize = 0.015, colors = {'#FFFFE9A0', '#00FF8A2A'}},
    trail = {glow = 4, maxParticles = 220, shape = 'sphere', shapeSize = {0.05, 0, 0}, directionMode = 'outward', spread = 0, lifetime = {0.25, 0.45}, speed = {0.1, 0.5}, startSize = {0.2, 0.28}, endSize = 0.03, colors = {'#E07FF6E8', '#0036C8D8'}},
    blast = {glow = 5, soft = 1.5, maxParticles = 260, shape = 'hemisphere', shapeSize = {0.5, 0, 0}, directionMode = 'outward', spread = 0, lifetime = {0.22, 0.5}, speed = {3, 9}, damping = 4, startSize = {0.7, 1.2}, endSize = {0.1, 0.25}, colors = {'#FFB8FFF2', '#0020A8C8'}},
    smoke = {soft = 0.6, maxParticles = 240, shape = 'hemisphere', shapeSize = {0.5, 0, 0}, directionMode = 'outward', spread = 0, lifetime = {0.6, 1.1}, speed = {0.6, 1.8}, gravity = m.vec3(0.4, 3, 0.1), damping = 1, startSize = {0.35, 0.6}, endSize = {0.8, 1.2}, colors = {'#785C6072', '#005C6072'}},
    rain = {wet = true, maxParticles = 1500, shape = 'ring', shapeSize = {10, 0, 0}, shapeThickness = 10, spread = 0, direction = m.vec3(0.08, -1, 0.05), lifetime = {0.55, 0.75}, speed = {17, 21}, startSize = {0.012, 0.018}, endSize = 0.012, facing = 'velocity', stretch = 0.075, colors = {'#70DCE8F6', '#70DCE8F6'}},
    ripples = {wet = true, maxParticles = 260, shape = 'box', shapeSize = {13, 0.02, 13}, spread = 0, lifetime = {0.15, 0.3}, speed = {0.4, 1.1}, startSize = {0.05, 0.09}, endSize = 0.12, facing = 'horizontal', colors = {'#A0D8E8F6', '#00D8E8F6'}},
    beacon = {glow = 3, maxParticles = 120, shape = 'ring', shapeSize = {1.5, 0, 0}, spread = 0, direction = m.vec3(0, 1, 0), lifetime = {0.8, 1.3}, speed = {0.8, 1.6}, startSize = {0.09, 0.15}, endSize = 0.03, colors = {'#FFFFD76A', '#00FFB636'}},
}

-- The drops that fall around the eye in each second of a full storm, in front of the sheets of rain of the haze, and how high over it the middle of their ring lies. The ring leaves out the first meters around the eye, where a drop would cross the picture as a wide beam.
Effects.rainRate = {rich = 1900, plain = 1200}
Effects.rainHeight = 7

-- How far in front of the eye the drops jump up from the ground, in meters.
Effects.rippleReach = 7

-- How high over the ground a burst lets its puffs go, all of them sideways or up, so the ground cuts through none of them.
Effects.clearance = 0.9

-- The least light that the wet kinds give back, however dark the night is.
Effects.shine = 0.85

function Effects:init(world, physics)
    self.physics = physics
    self.emitters = {}
    self.owed = {}
    self.rainRate = Effects.rainRate.rich
    local puff = Textures.puff(0.35)
    local glow = Textures.puff(1)
    for name, kind in pairs(Effects.kinds) do
        local material = graphics3d.newMaterial({model = 'unlit', shader = graphics3d.surfaceShader('particle'), alphaMode = 'blend', blend = kind.glow and 'additive' or 'normal'})
        local options = {rate = 0, seed = 17, materials = {material}}
        for key, value in pairs(kind) do
            if key ~= 'glow' and key ~= 'wet' and key ~= 'soft' then
                options[key] = value
            end
        end
        material:set('particle_texture', kind.glow and glow or puff)
        material:set('particle_color', {kind.glow or 1, kind.glow or 1, kind.glow or 1, 1})
        local emitter = particles3d.newEmitter(options)
        world:add(emitter)
        self.emitters[name] = {emitter = emitter, material = material, glow = kind.glow, wet = kind.wet, soft = kind.soft}
    end
end

function Effects:setDetail(rich)
    self.rainRate = rich and Effects.rainRate.rich or Effects.rainRate.plain
    for _, kind in pairs(self.emitters) do
        kind.material.softDistance = rich and kind.soft or 0
    end
end

-- Lets `count` particles of a kind go from a point.
function Effects:emit(name, position, count)
    local emitter = self.emitters[name].emitter
    emitter.position = position
    emitter:burst(count)
end

-- Lets the particles go that a steady stream owes after the share `amount` of a particle, and keeps the rest for later in the table `stream`.
function Effects:pour(name, stream, position, amount)
    local owed = (stream[name] or 0) + amount
    local count = math.floor(owed)
    stream[name] = owed - count
    if count > 0 then
        self:emit(name, position, count)
    end
end

function Effects:dust(position)
    self:emit('dust', position + m.vec3(0, 0.06, 0), 3)
end

function Effects:splash(position)
    self:emit('splash', position, 26)
end

function Effects:sparks(position)
    self:emit('sparks', position, 16)
end

-- The point over a place that is high enough for the puffs of a burst.
function Effects:overGround(position)
    local up = m.vec3(0, 0.2, 0)
    local hit = self.physics:raycast(m.ray3d(position + up, m.vec3(0, -1, 0), Effects.clearance + up.y), {mask = 'world'})
    return hit and hit.point + m.vec3(0, Effects.clearance, 0) or position
end

function Effects:burst(position)
    local over = self:overGround(position)
    self:emit('blast', over, 34)
    self:emit('sparks', position, 46)
    self:emit('smoke', over, 8)
end

function Effects:breakdown(position)
    self:emit('sparks', position, 40)
    self:emit('smoke', self:overGround(position), 8)
end

function Effects:trail(position, dt, stream)
    self:pour('trail', stream, position, 90 * dt)
end

function Effects:skid(position, dt, stream)
    self:pour('skid', stream, position, 26 * dt)
end

-- The light that rises from the place that the task names.
function Effects:mark(position, dt)
    self:pour('beacon', self.owed, position + m.vec3(0, 0.1, 0), 34 * dt)
end

-- The rain around the eye and the drops that jump up from the ground before it.
function Effects:rain(camera, ground, storm, dt)
    if storm < 0.05 then
        return
    end
    local eye = camera.position
    local front = eye + camera.forward * Effects.rippleReach
    self:pour('rain', self.owed, eye + m.vec3(0, Effects.rainHeight, 0), self.rainRate * storm * dt)
    self:pour('ripples', self.owed, m.vec3(front.x, ground + 0.03, front.z), self.rainRate * 0.45 * storm * dt)
end

-- Moves the particles. The dust and the smoke darken with the night, whose light is the share `daylight` of the day.
function Effects:update(dt, daylight)
    for _, kind in pairs(self.emitters) do
        kind.emitter:update(dt)
        if not kind.glow then
            local light = kind.wet and math.max(daylight, Effects.shine) or daylight
            kind.material:set('particle_color', {light, light, light * 1.05, 1})
        end
    end
end

return Effects
