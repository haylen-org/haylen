-- The fire of the campsite model: the file brings the stones, the logs, the embers and the light, and the flames are particles that burn between the logs, drawn with the painted flames of the particle library.
local assets = require('haylen.assets')
local haylen = require('haylen')
local particles3d = require('haylen.particles3d')

local Town = require('categories.lighting-2d.town')

local CampsiteFire = haylen.class('CampsiteFire')

-- Lights the fire in a render world at the foot of the campfire of the model, `scale` times its size.
function CampsiteFire:init(world, foot, scale)
    local atlas = assets.load(Town.effects, 'spriteAtlas2d', {filter = 'linear'})
    local frames = {}
    for index = 1, 4 do
        frames[index] = atlas:source('flame-' .. index)
    end
    self.flames = particles3d.newEmitter({
        texture = atlas.texture,
        frames = frames,
        frameMode = 'loopRandomStart',
        frameRate = 12,
        rate = 26,
        prewarm = 1,
        maxParticles = 32,
        lifetime = {0.5, 0.8},
        speed = {0.3 * scale, 0.55 * scale},
        spread = 0.25,
        shape = 'sphere',
        shapeSize = {0.05 * scale, 0.03 * scale, 0.05 * scale},
        startSize = {0.44 * scale, 0.54 * scale},
        endSize = {0.12 * scale, 0.18 * scale},
        sizeCurve = 'quadIn',
        colors = {{r = 1.8, g = 0.9, b = 0.12, a = 0}, {r = 1.8, g = 0.9, b = 0.12, a = 1}, {r = 1.5, g = 0.5, b = 0.05, a = 0.9}, {r = 0.5, g = 0.08, b = 0.04, a = 0}},
        colorTimes = {0, 0.12, 0.6, 1},
        blend = 'additive',
        seed = 5,
    })
    self.flames.position = {foot.x, foot.y + 0.24 * scale, foot.z}
    world:add(self.flames)
end

function CampsiteFire:update(dt)
    self.flames:update(dt)
end

return CampsiteFire
