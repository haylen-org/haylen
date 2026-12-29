-- Fireworks: rockets are Lua objects with a glowing ribbon and a few sparks each, launched from behind a sleeping village so they burst inside the canvas, and at the top of their flight they burst into a flash and one of four shells of stars that draw ribbons, a ball, a ring, a ball in a ring or a golden willow, then a crackle of sparkles, while the light of the bursts falls on the village.
local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local m = require('haylen.math')
local particles2d = require('haylen.particles2d')

local ParticleTest = require('categories.particles-2d.particle-test')
local Town = require('categories.lighting-2d.town')

local Fireworks = haylen.class('Fireworks', ParticleTest)

Fireworks.code = [[
local apex = top + 360  -- High enough for the stars, inside the canvas.
rocket.vy = -math.sqrt(2 * gravity * (ground - apex))
local stars = particles2d.newEmitter({texture = dot, rate = 0, bursts = {{time = 0, count = shell.count}}, duration = 0.1})
stars:configure({speed = shell.speed, spread = m.tau, gravity = {0, shell.gravity}, damping = shell.damping})  -- One speed makes a ring.
stars:configure({trail = {length = 10, lifetime = 0.5, widthStart = 14}})  -- Each star draws a ribbon.
local crackle = particles2d.newEmitter({texture = sparkle, rate = 0, bursts = {{time = 0.5, count = 40}}})]]

Fireworks.gravity = 620
Fireworks.ground = 420
-- The houses of the village alternate along the ground, one every this many units, across the whole canvas.
Fireworks.houses = {'cottage', 'stone-house'}
Fireworks.spacing = 440
-- The shells by the layers of their stars, each with how many there are, how fast they fly, how long they live, how strongly they fall and slow down and how long their ribbons are.
Fireworks.shells = {
    {{count = 100, speed = {260, 400}, lifetime = {1.4, 2}, gravity = 160, damping = 1.3, ribbon = 0.5}},
    {{count = 56, speed = 430, lifetime = {1.2, 1.4}, gravity = 120, damping = 1.4, ribbon = 0.4}},
    {{count = 48, speed = 460, lifetime = {1.3, 1.5}, gravity = 120, damping = 1.4, ribbon = 0.35}, {count = 60, speed = {80, 220}, lifetime = {1.2, 1.7}, gravity = 140, damping = 1.2, ribbon = 0.4, tinted = true}},
    {{count = 80, speed = {200, 330}, lifetime = {2, 2.7}, gravity = 230, damping = 1.1, ribbon = 1, gold = true}},
}
Fireworks.gold = 0.75
-- The colors of the village by night and in the full light of a burst.
Fireworks.night, Fireworks.lit = '#FF3A4466', '#FFB9C2E8'

function Fireworks:init(entry)
    Fireworks.super.init(self, entry)
    self.random = m.random(33)
    self.soft, self.spark, self.sparkle = 'soft-dot', 'hard-dot', 'sparkle'
    self.rockets, self.effects = {}, {}
    self.town = Town()
    self.glowLine = ParticleTest.library('glow-line')
    self.clock, self.light = 0, 0
end

function Fireworks:enter()
    self:frame{hint = 'A click, a tap, Enter or the south button launches a rocket toward the cursor. Rockets also launch on their own.', code = Fireworks.code, cursor = true}
end

-- Launches a rocket toward `targetX` whose flight peaks at a random height that leaves room for its stars inside the canvas.
function Fireworks:launch(targetX)
    local area = self.camera:visibleBounds()
    local x = self.random:range(-500, 500)
    local trail = particles2d.newTrail({lifetime = 0.45, minDistance = 6, maxPoints = 96, widthStart = 16, widthEnd = 0, colors = {'#F0FFF0C0', '#A0FFA040', '#00FF6020'}, texture = self.glowLine, blend = 'additive', layer = 2})
    local sparks = particles2d.newEmitter(ParticleTest.look(self.spark, {rate = 40, lifetime = {0.4, 0.8}, speed = {10, 60}, spread = 6.2832, gravity = {0, 160}, startSize = {7, 11}, endSize = 0, colors = {'#FFFFE0A0', '#FFFF9040', '#00802000'}, blend = 'additive', layer = 2, seed = self.random:integer(1, 100000)}))
    local apex = self.random:range(area.y + 360, area.y + area.height * 0.45)
    local rise = math.sqrt(2 * Fireworks.gravity * (Fireworks.ground - apex))
    self.rockets[#self.rockets + 1] = {x = x, y = Fireworks.ground, vx = (targetX - x) * 0.35, vy = -rise, parts = {trail, sparks}}
    self.effects[#self.effects + 1] = trail
    self.effects[#self.effects + 1] = sparks
end

-- Bursts into a flash, the stars of a random shell and a crackle in the colors of one hue.
function Fireworks:burst(x, y)
    local shell = Fireworks.shells[self.random:integer(1, #Fireworks.shells)]
    local hue = shell[1].gold and Fireworks.gold or self.random:range(0, m.tau)
    local color, tint = m.fromHsv(hue, 0.7, 1), m.fromHsv(hue + 0.63, 0.9, 1)
    local seed = self.random:integer(1, 100000)
    local bursts = {
        particles2d.newEmitter(ParticleTest.look(self.soft, {rate = 0, bursts = {{time = 0, count = 1}}, duration = 0.1, lifetime = 0.35, speed = 0, startSize = 260, endSize = 420, colors = {'#E0FFFFFF', color:withAlpha(0.5), tint:withAlpha(0)}, blend = 'additive', layer = 3, seed = seed})),
        particles2d.newEmitter(ParticleTest.look(self.sparkle, {rate = 0, bursts = {{time = 0.5, count = 40}}, duration = 0.6, lifetime = {0.4, 0.8}, speed = {80, 300}, spread = m.tau, gravity = {0, 200}, startSize = {18, 28}, endSize = {18, 28}, colors = {'#FFFFFFFF', tint}, blend = 'additive', layer = 4, seed = seed + 1})),
    }
    for index, layer in ipairs(shell) do
        bursts[#bursts + 1] = self:newStars(layer, layer.tinted and tint or color, layer.tinted and color or tint, seed + 1 + index)
    end
    for _, emitter in ipairs(bursts) do
        emitter.position = {x, y}
        self.effects[#self.effects + 1] = emitter
    end
    self.light = 1
end

-- Makes the stars of one layer of a shell, which turn from white to `color` and fade in `tint`, each with a ribbon behind it.
function Fireworks:newStars(layer, color, tint, seed)
    return particles2d.newEmitter(ParticleTest.look(self.soft, {
        rate = 0, bursts = {{time = 0, count = layer.count}}, duration = 0.1, maxParticles = 128, seed = seed,
        lifetime = layer.lifetime, speed = layer.speed, spread = m.tau, gravity = {0, layer.gravity}, damping = layer.damping,
        startSize = {24, 32}, endSize = 4, colors = {'#FFFFFFFF', color, tint:withAlpha(0)}, blend = 'additive', layer = 3,
        trail = {length = 12, lifetime = layer.ribbon, widthStart = 14, widthEnd = 0, colors = {'#E0FFFFFF', '#00FFFFFF'}, texture = self.glowLine},
    }))
end

function Fireworks:update(dt)
    Fireworks.super.update(self, dt)
    self.clock = self.clock + dt
    self.light = self.light * math.exp(-3 * dt)
    if self:pressed() then
        self:launch(self.cursorX)
    elseif self.clock > 0.9 then
        self:launch(self.random:range(-700, 700))
        self.clock = 0
    end

    local flying = {}
    for _, rocket in ipairs(self.rockets) do
        rocket.vy = rocket.vy + Fireworks.gravity * dt
        rocket.x, rocket.y = rocket.x + rocket.vx * dt, rocket.y + rocket.vy * dt
        for _, part in ipairs(rocket.parts) do
            part.position = {rocket.x, rocket.y}
        end
        if rocket.vy >= 0 then
            for _, part in ipairs(rocket.parts) do
                part.emitting = false
            end
            self:burst(rocket.x, rocket.y)
        else
            flying[#flying + 1] = rocket
        end
    end
    self.rockets = flying

    local alive, count = {}, 0
    for _, emitter in ipairs(self.effects) do
        emitter:update(dt)
        count = count + emitter.count
        if emitter.alive then
            alive[#alive + 1] = emitter
        end
    end
    self.effects = alive
    self:report('%d %s, and the sky holds %d particles and points of ribbons.', #self.rockets, #self.rockets == 1 and 'rocket climbs' or 'rockets climb', count)
end

function Fireworks:draw(area)
    ParticleTest.backdrop({0.01, 0.01, 0.06}, {0.08, 0.07, 0.18})
    Town.strip(self.town.hills, Fireworks.ground + 40, 260, -9, '#FF262C52')
    local bounds = graphics2d.canvasBounds()
    local village = m.color(Fireworks.night):lerp(m.color(Fireworks.lit), self.light * 0.6)
    local spacing = Fireworks.spacing
    local first = math.floor(bounds.x / spacing)
    for index = first, math.ceil(bounds:right() / spacing) do
        self.town:house(Fireworks.houses[index % 2 + 1], (index + 0.5) * spacing, Fireworks.ground + 40, 0.55, 6, 1, village)
    end
    ParticleTest.paveFloor('grass', Fireworks.ground + 36, 110, '#FF34406A')
    for _, emitter in ipairs(self.effects) do
        emitter:draw()
    end
end

return Fireworks
