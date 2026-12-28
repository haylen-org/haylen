-- Bounds and draw order: `bounds` is a rectangle relative to the emitter that particles stay in, where `boundsMode = 'kill'` removes the ones that leave it and `'wrap'` brings them back on the other side, and `particleOrder` draws new particles above the older ones with `'oldestFirst'` or below them with `'newestFirst'`. At the night festival a cloud rains on a terrace, snow falls in a shop window and two braziers smoke.

local graphics2d = require('haylen.graphics2d')
local haylen = require('haylen')
local m = require('haylen.math')
local particles2d = require('haylen.particles2d')
local ui = require('haylen.ui')

local Festival = require('categories.particles-2d.festival')
local ParticleTest = require('categories.particles-2d.particle-test')

local BoundsOrder = haylen.class('BoundsOrder', ParticleTest)

BoundsOrder.code = [[
local rain = particles2d.newEmitter({texture = streak, rate = 150, speed = {950, 1100}})
rain:configure({bounds = {-400, -20, 800, 800}, boundsMode = 'kill'})  -- Dies at the ground.
snow:configure({bounds = {-260, -300, 520, 600}, boundsMode = 'wrap'})  -- Comes back.
smoke:configure({particleOrder = 'newestFirst'})  -- New puffs draw below the older ones.
rain:configure({bounds = false})  -- Removes the bounds.]]

BoundsOrder.cloud = -480
BoundsOrder.snowBox = {-220, -330, 520, 600}
BoundsOrder.captionY = 374
-- The edge of the square, and the line in front of it that the braziers stand on.
BoundsOrder.square, BoundsOrder.stand, BoundsOrder.brazier = 290, 350, 130
-- The two smokes stand closer than the length of their option, which their captions break after its name.
BoundsOrder.smoke = {440, 820}

function BoundsOrder:init(entry)
    BoundsOrder.super.init(self, entry)
    self.festival = Festival()
    self.ground = 300
    self.groundRect = {-1020, self.ground, 840, 700}
    self.bounded = true
    self.wind = 60

    self.rain = particles2d.newEmitter(ParticleTest.look('rain-streak', {rate = 150, lifetime = 3, speed = {950, 1100}, direction = 1.62, spread = 0.03, startSize = 70, endSize = 70, colors = {'#D0B8D0FF'}, shape = 'rectangle', shapeSize = {280, 4}, bounds = self:rainBounds(), boundsMode = 'kill', maxParticles = 512, layer = 2, seed = 241}))
    self.rain.x, self.rain.y = -600, BoundsOrder.cloud

    local box = BoundsOrder.snowBox
    self.snow = particles2d.newEmitter(ParticleTest.look('snowflake', {rate = 14, prewarm = 10, lifetime = {10, 12}, speed = {20, 60}, direction = 1.5708, spread = 1, gravity = {self.wind, 30}, turbulence = {strength = 30, frequency = 0.01, speed = 0.4}, startSize = {20, 38}, endSizeScale = 1, rotation = {0, m.tau}, spin = {-1, 1}, colors = {'#00FFFFFF', '#FFFFFFFF', '#FFFFFFFF', '#00FFFFFF'}, colorTimes = {0, 0.05, 0.9, 1}, shape = 'rectangle', shapeSize = {box[3] / 2, box[4] / 2}, bounds = {-box[3] / 2, -box[4] / 2, box[3], box[4]}, boundsMode = 'wrap', maxParticles = 256, layer = 2, seed = 242}))
    self.snow.x, self.snow.y = box[1] + box[3] / 2, box[2] + box[4] / 2

    local smoke = ParticleTest.look('smoke-puff', {rate = 12, lifetime = {3, 3.5}, speed = {60, 90}, spread = 0.4, startSize = {60, 80}, endSize = {180, 220}, rotation = {0, m.tau}, spin = {-0.5, 0.5}, colors = {'#FFFFC060', '#FFC07040', '#E0505060', '#00404050'}, maxParticles = 64, layer = 2})
    smoke.particleOrder, smoke.seed = 'oldestFirst', 243
    self.oldestFirst = particles2d.newEmitter(smoke)
    smoke.particleOrder, smoke.seed = 'newestFirst', 244
    self.newestFirst = particles2d.newEmitter(smoke)
    local coals = BoundsOrder.stand - BoundsOrder.brazier * 0.72
    self.oldestFirst.x, self.oldestFirst.y = BoundsOrder.smoke[1], coals
    self.newestFirst.x, self.newestFirst.y = BoundsOrder.smoke[2], coals

    self.emitters = {self.rain, self.snow, self.oldestFirst, self.newestFirst}
end

-- Returns the bounds of the rain, from just above its cloud down to the ground, or `false`, which removes them.
function BoundsOrder:rainBounds()
    return self.bounded and {-400, -20, 800, self.ground - BoundsOrder.cloud + 20} or false
end

function BoundsOrder:enter()
    self:frame{
        hint = 'The rain dies where it reaches the ground because its bounds end there, and falls through it without them. The snow wraps around its box in the wind. The left smoke draws each new puff on top and the right one below the older puffs.',
        code = BoundsOrder.code,
        controls = {
            ui.toggle{id = 'bounded', text = 'Bounds on the rain', checked = self.bounded, onChange = function(event)
                self.bounded = event.checked
                self.rain:configure({bounds = self:rainBounds()})
            end},
            ui.formField{label = 'Height of the ground', ui.slider{id = 'ground', min = -100, max = 450, value = self.ground, showValue = true, decimals = 0, onChange = function(event)
                self.ground = event.value
                self.groundRect[2] = event.value
                self.rain:configure({bounds = self:rainBounds()})
            end}},
            ui.formField{label = 'Wind over the snow', ui.slider{id = 'wind', min = -200, max = 200, value = self.wind, showValue = true, decimals = 0, onChange = function(event)
                self.wind = event.value
                self.snow:configure({gravity = {event.value, 30}})
            end}},
        },
        focus = 'bounded',
    }
end

function BoundsOrder:update(dt)
    BoundsOrder.super.update(self, dt)
    self.festival:update(dt)
    ParticleTest.updateAll(self.emitters, dt)
    local rain = self.bounded and string.format('dies at the ground at %.0f', self.ground) or 'falls through the ground'
    self:report('%d raindrops: the rain %s, and %d flakes wrap around their box in a wind of %.0f.', self.rain.count, rain, self.snow.count, self.wind)
end

-- Draws the stone terrace under the rain from the height of its ground down.
function BoundsOrder:drawTerrace()
    local rect = self.groundRect
    local x, y, width, height = rect[1], rect[2], rect[3], rect[4]
    graphics2d.drawRect({x - 6, y - 6, width + 12, height}, Festival.outline, {layer = 0})
    self.festival.cobbles:paint(x, y, width, height, 1, '#FF8C86AC')
    graphics2d.drawRect({x, y, width, 10}, '#50FFFFFF', {layer = 1})
end

-- Draws the shop window that the snow falls in, with two pines on a bed of snow.
function BoundsOrder:drawWindow()
    local box = BoundsOrder.snowBox
    local x, y, width, bottom = box[1], box[2], box[3], box[2] + box[4]
    Festival.post(x + 60, bottom, BoundsOrder.stand, 30, 0)
    Festival.post(x + width - 60, bottom, BoundsOrder.stand, 30, 0)
    Festival.board(box, '#FF1B2A55', 1)
    self.festival.town:tree('pine', x + 130, bottom - 24, 330, 1)
    self.festival.town:tree('pine', x + 390, bottom - 14, 250, 1, true)
    graphics2d.drawShape({x + 4, bottom - 44, width - 8, 42}, {radius = 20, color = '#FFD5E2FA', layer = 1})
end

function BoundsOrder:draw(area)
    local festival, captionY = self.festival, BoundsOrder.captionY
    festival:draw(BoundsOrder.square)
    self:drawTerrace()
    self:drawWindow()
    for _, x in ipairs(BoundsOrder.smoke) do
        festival:prop('brazier', x, BoundsOrder.stand, BoundsOrder.brazier)
    end
    ParticleTest.drawAll(self.emitters)
    festival:rainCloud(self.rain.x, BoundsOrder.cloud + 6, 660, 3)
    Festival.caption('Rain that dies', -600, captionY, "boundsMode = 'kill'")
    Festival.caption('Snow that wraps', 40, captionY, "boundsMode = 'wrap'")
    Festival.caption('New on top', BoundsOrder.smoke[1], captionY, "particleOrder =\n'oldestFirst'")
    Festival.caption('New below', BoundsOrder.smoke[2], captionY, "particleOrder =\n'newestFirst'")
end

return BoundsOrder
